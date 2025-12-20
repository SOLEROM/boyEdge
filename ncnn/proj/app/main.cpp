#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "net.h"
#include "mat.h"

static bool ends_with(const std::string& s, const char* suf)
{
    size_t n = std::strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

static std::vector<std::string> list_jpegs(const char* dir)
{
    std::vector<std::string> out;
    DIR* d = opendir(dir);
    if (!d) return out;

    while (auto* e = readdir(d))
    {
        if (e->d_name[0] == '.') continue;
        std::string p = std::string(dir) + "/" + e->d_name;

        if (ends_with(p, ".jpg") || ends_with(p, ".jpeg") ||
            ends_with(p, ".JPG") || ends_with(p, ".JPEG"))
        {
            out.push_back(p);
        }
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

static inline float sigmoid(float x)
{
    return 1.f / (1.f + std::exp(-x));
}

struct Object
{
    float x0, y0, x1, y1;
    int label;
    float prob;
};

static void draw_rect(unsigned char* rgb, int w, int h, int x0, int y0, int x1, int y1)
{
    x0 = std::max(0, std::min(x0, w - 1));
    x1 = std::max(0, std::min(x1, w - 1));
    y0 = std::max(0, std::min(y0, h - 1));
    y1 = std::max(0, std::min(y1, h - 1));
    if (x1 <= x0 || y1 <= y0) return;

    auto put = [&](int x, int y)
    {
        unsigned char* p = rgb + (y * w + x) * 3;
        p[0] = 255; p[1] = 255; p[2] = 255;
    };

    for (int x = x0; x <= x1; x++) { put(x, y0); put(x, y1); }
    for (int y = y0; y <= y1; y++) { put(x0, y); put(x1, y); }
}

static float iou(const Object& a, const Object& b)
{
    float inter_x0 = std::max(a.x0, b.x0);
    float inter_y0 = std::max(a.y0, b.y0);
    float inter_x1 = std::min(a.x1, b.x1);
    float inter_y1 = std::min(a.y1, b.y1);

    float iw = std::max(0.f, inter_x1 - inter_x0);
    float ih = std::max(0.f, inter_y1 - inter_y0);
    float inter = iw * ih;

    float area_a = std::max(0.f, a.x1 - a.x0) * std::max(0.f, a.y1 - a.y0);
    float area_b = std::max(0.f, b.x1 - b.x0) * std::max(0.f, b.y1 - b.y0);
    float uni = area_a + area_b - inter;
    return uni > 0.f ? inter / uni : 0.f;
}

static void nms_sorted(std::vector<Object>& objs, float nms_thresh)
{
    std::sort(objs.begin(), objs.end(),
              [](const Object& a, const Object& b){ return a.prob > b.prob; });

    std::vector<int> keep;
    keep.reserve(objs.size());

    for (size_t i = 0; i < objs.size(); i++)
    {
        bool drop = false;
        for (int j : keep)
        {
            if (objs[i].label != objs[j].label) continue;
            if (iou(objs[i], objs[j]) > nms_thresh) { drop = true; break; }
        }
        if (!drop) keep.push_back((int)i);
    }

    std::vector<Object> out;
    out.reserve(keep.size());
    for (int idx : keep) out.push_back(objs[idx]);
    objs.swap(out);
}

// Letterbox to fixed size using ncnn resize; compatible with channel() returning Mat view.
static ncnn::Mat letterbox_rgb(const unsigned char* rgb, int w, int h,
                               int target_w, int target_h,
                               float& scale, int& pad_x, int& pad_y)
{
    scale = std::min(target_w / (float)w, target_h / (float)h);
    int new_w = (int)std::round(w * scale);
    int new_h = (int)std::round(h * scale);

    pad_x = (target_w - new_w) / 2;
    pad_y = (target_h - new_h) / 2;

    ncnn::Mat in = ncnn::Mat::from_pixels(rgb, ncnn::Mat::PIXEL_RGB, w, h);

    ncnn::Mat resized;
    ncnn::resize_bilinear(in, resized, new_w, new_h);

    ncnn::Mat out(target_w, target_h, 3);
    out.fill(114.f);

    for (int y = 0; y < new_h; y++)
    {
        const float* sp0 = (const float*)resized.channel(0).row(y);
        const float* sp1 = (const float*)resized.channel(1).row(y);
        const float* sp2 = (const float*)resized.channel(2).row(y);

        float* dp0 = (float*)out.channel(0).row(y + pad_y) + pad_x;
        float* dp1 = (float*)out.channel(1).row(y + pad_y) + pad_x;
        float* dp2 = (float*)out.channel(2).row(y + pad_y) + pad_x;

        std::memcpy(dp0, sp0, new_w * sizeof(float));
        std::memcpy(dp1, sp1, new_w * sizeof(float));
        std::memcpy(dp2, sp2, new_w * sizeof(float));
    }

    return out;
}

static inline float mat2d_at(const ncnn::Mat& m, int y, int x)
{
    // supports shapes where m.c==1 and m is effectively 2D (h x w) or (w x h)
    const float* row = (const float*)m.row(y);
    return row[x];
}

// Decode flat YOLO output: feat shape h=25200, w=85, c=1 (as you observed).
// Interpretation: each row is [cx, cy, w, h, obj, cls0..cls79].
// Some exports already apply sigmoid to obj/cls; some do not.
// We will apply sigmoid to obj and cls to be safe.
static void decode_flat_yolo(const ncnn::Mat& feat,
                             int in_size,
                             float conf_thresh,
                             std::vector<Object>& objects,
                             int num_classes = 80)
{
    if (feat.c != 1) return;

    int W = feat.w; // expected 5+num_classes
    int H = feat.h; // expected 25200

    if (W != 5 + num_classes) return;

    for (int i = 0; i < H; i++)
    {
        float cx = mat2d_at(feat, i, 0);
        float cy = mat2d_at(feat, i, 1);
        float bw = mat2d_at(feat, i, 2);
        float bh = mat2d_at(feat, i, 3);
        float obj = mat2d_at(feat, i, 4);

        // Make it robust across exports
        obj = sigmoid(obj);

        int best_cls = -1;
        float best_cp = 0.f;
        for (int c = 0; c < num_classes; c++)
        {
            float cp = mat2d_at(feat, i, 5 + c);
            cp = sigmoid(cp);
            if (cp > best_cp) { best_cp = cp; best_cls = c; }
        }

        float prob = obj * best_cp;
        if (prob < conf_thresh) continue;

        // Many YOLOv5 exports give coordinates already in input pixel space (0..640).
        // Clamp to input range to avoid crazy boxes if interpretation is slightly off.
        float x0 = cx - bw * 0.5f;
        float y0 = cy - bh * 0.5f;
        float x1 = cx + bw * 0.5f;
        float y1 = cy + bh * 0.5f;

        // clamp
        x0 = std::max(0.f, std::min(x0, (float)in_size));
        y0 = std::max(0.f, std::min(y0, (float)in_size));
        x1 = std::max(0.f, std::min(x1, (float)in_size));
        y1 = std::max(0.f, std::min(y1, (float)in_size));

        Object o;
        o.x0 = x0; o.y0 = y0; o.x1 = x1; o.y1 = y1;
        o.label = best_cls;
        o.prob = prob;
        objects.push_back(o);
    }
}

int main(int argc, char** argv)
{
    const char* param = nullptr;
    const char* bin   = nullptr;
    const char* in_dir = nullptr;
    const char* out_dir = nullptr;

    float conf_thresh = 0.10f;
    float nms_thresh  = 0.45f;
    int input_size    = 640;
    int threads       = 4;

    const char* input_blob = "in0";
    const char* output_blob = "out0"; // from your runtime log

    for (int i = 1; i < argc; i++)
    {
        if (!std::strcmp(argv[i], "--param") && i + 1 < argc) param = argv[++i];
        else if (!std::strcmp(argv[i], "--bin") && i + 1 < argc) bin = argv[++i];
        else if (!std::strcmp(argv[i], "--input") && i + 1 < argc) in_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--output") && i + 1 < argc) out_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--conf") && i + 1 < argc) conf_thresh = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--nms") && i + 1 < argc) nms_thresh = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) input_size = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--threads") && i + 1 < argc) threads = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--input-blob") && i + 1 < argc) input_blob = argv[++i];
        else if (!std::strcmp(argv[i], "--output-blob") && i + 1 < argc) output_blob = argv[++i];
    }

    if (!param || !bin || !in_dir || !out_dir)
    {
        std::fprintf(stderr,
            "Usage:\n"
            "  %s --param model.param --bin model.bin --input /dir/jpegs --output /dir/out "
            "[--conf 0.10] [--nms 0.45] [--size 640] [--threads 4] "
            "[--input-blob in0] [--output-blob out0]\n",
            argv[0]);
        return 2;
    }

    mkdir(out_dir, 0755);

    ncnn::Net net;
    net.opt.use_vulkan_compute = false;
    net.opt.num_threads = threads;

    if (net.load_param(param) != 0) { std::fprintf(stderr, "load_param failed\n"); return 3; }
    if (net.load_model(bin)   != 0) { std::fprintf(stderr, "load_model failed\n"); return 3; }

    auto imgs = list_jpegs(in_dir);
    std::fprintf(stderr, "Found %zu images\n", imgs.size());

    for (auto& path : imgs)
    {
        int w=0, h=0, c=0;
        unsigned char* data = stbi_load(path.c_str(), &w, &h, &c, 3);
        if (!data)
        {
            std::fprintf(stderr, "stbi_load failed: %s\n", path.c_str());
            continue;
        }

        float scale = 1.f;
        int pad_x = 0, pad_y = 0;
        ncnn::Mat in = letterbox_rgb(data, w, h, input_size, input_size, scale, pad_x, pad_y);

        const float norm_vals[3] = {1.f/255.f, 1.f/255.f, 1.f/255.f};
        in.substract_mean_normalize(nullptr, norm_vals);

        ncnn::Extractor ex = net.create_extractor();
        ex.input(input_blob, in);

        ncnn::Mat out;
        if (ex.extract(output_blob, out) != 0)
        {
            std::fprintf(stderr, "extract failed for %s\n", output_blob);
            stbi_image_free(data);
            continue;
        }

        std::fprintf(stderr, "OUT %s shape: w=%d h=%d c=%d\n", output_blob, out.w, out.h, out.c);

        std::vector<Object> objects;
        decode_flat_yolo(out, input_size, conf_thresh, objects, 80);
        nms_sorted(objects, nms_thresh);

        // map to original image coords (reverse letterbox)
        for (auto& o : objects)
        {
            float x0 = (o.x0 - pad_x) / scale;
            float y0 = (o.y0 - pad_y) / scale;
            float x1 = (o.x1 - pad_x) / scale;
            float y1 = (o.y1 - pad_y) / scale;

            o.x0 = std::max(0.f, std::min(x0, (float)w));
            o.y0 = std::max(0.f, std::min(y0, (float)h));
            o.x1 = std::max(0.f, std::min(x1, (float)w));
            o.y1 = std::max(0.f, std::min(y1, (float)h));
        }

        // draw + save
        std::string base = path.substr(path.find_last_of('/') + 1);
        std::string outp = std::string(out_dir) + "/" + base;

        for (const auto& o : objects)
        {
            draw_rect(data, w, h,
                      (int)std::round(o.x0), (int)std::round(o.y0),
                      (int)std::round(o.x1), (int)std::round(o.y1));
            std::fprintf(stderr, "DET: %s cls=%d prob=%.3f box=[%.1f %.1f %.1f %.1f]\n",
                         base.c_str(), o.label, o.prob, o.x0, o.y0, o.x1, o.y1);
        }

        int ok = stbi_write_jpg(outp.c_str(), w, h, 3, data, 90);
        stbi_image_free(data);

        if (!ok)
        {
            std::fprintf(stderr, "WRITE FAILED: %s\n", outp.c_str());
            continue;
        }

        std::fprintf(stderr, "OK: %s (%zu boxes)\n", base.c_str(), objects.size());
    }

    return 0;
}
