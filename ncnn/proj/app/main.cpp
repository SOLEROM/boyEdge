#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <vector>

#include <cmath>
#include <math.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "net.h"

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
    return out;
}

int main(int argc, char** argv)
{
    const char* param = nullptr;
    const char* bin   = nullptr;
    const char* in_dir = nullptr;
    const char* out_dir = nullptr;

    // Optional overrides for blob names (so you can avoid recompiling)
    const char* input_blob  = "in0";
    const char* output_blob = "out0";

    for (int i = 1; i < argc; i++)
    {
        if (!std::strcmp(argv[i], "--param") && i + 1 < argc) param = argv[++i];
        else if (!std::strcmp(argv[i], "--bin") && i + 1 < argc) bin = argv[++i];
        else if (!std::strcmp(argv[i], "--input") && i + 1 < argc) in_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--output") && i + 1 < argc) out_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--input-blob") && i + 1 < argc) input_blob = argv[++i];
        else if (!std::strcmp(argv[i], "--output-blob") && i + 1 < argc) output_blob = argv[++i];
    }

    if (!param || !bin || !in_dir || !out_dir)
    {
        std::fprintf(stderr,
            "Usage:\n"
            "  %s --param model.param --bin model.bin --input /dir/jpegs --output /dir/out "
            "[--input-blob NAME] [--output-blob NAME]\n",
            argv[0]);
        return 2;
    }

    ncnn::Net net;
    net.opt.use_vulkan_compute = false;
    net.opt.num_threads = 4; // adjust on target (RK3326 often 4)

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

        // NOTE: For real YOLO you typically resize/letterbox and normalize here.
        // This is a minimal proof-of-wiring.
        ncnn::Mat in = ncnn::Mat::from_pixels(data, ncnn::Mat::PIXEL_RGB, w, h);
        stbi_image_free(data);

        ncnn::Extractor ex = net.create_extractor();
        // For debugging:
        ex.input(input_blob, in);

        ncnn::Mat out;
        ex.extract(output_blob, out);

        // For now: output image copy to prove pipeline works end-to-end.
        std::string base = path.substr(path.find_last_of('/') + 1);
        std::string outp = std::string(out_dir) + "/" + base;

        int ww=0, hh=0, cc=0;
        unsigned char* d2 = stbi_load(path.c_str(), &ww, &hh, &cc, 3);
        if (d2)
        {
            stbi_write_jpg(outp.c_str(), ww, hh, 3, d2, 90);
            stbi_image_free(d2);
        }

        std::fprintf(stderr, "OK: %s\n", base.c_str());
    }

    return 0;
}

