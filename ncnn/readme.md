# ncnn


## host side
* converting YOLO weights into the runtime format you will use on the device
* cross-compiling binaries
* packaging and copying artifacts for bsp;

### docker

* 1. build docker image

```
docker build -f Dockerfile.edgeyolo -t edgeyolo:tools .
```


### tree

```
build_in_docker.sh      // build script in docker;
app     // cross compiled binaries for inference on device
yolov5  // yolov5 repo with export script
out     // output artifacts for device
```




### run

2. enter docker container

```
docker run --rm -it \
  -v "$PWD:/work" \
  edgeyolo:tools \
  /bin/bash

```

* 3. produce onnx

```
cd yolov5
pip install -r requirements.txt
```


* 4. run full build:

```
./build_in_docker_pt.sh /work/proj/yolov5 /work/proj/out yolov5s
```


* 5. build inference app

```

```


* after build artifcats:
```
    out/bin/edge_yolo_stub
    out/models/yolov5n.opt.param
    out/models/yolov5n.opt.bin
```


## device side
* Edge target run inference on your img using CPU YOLO via NCNN;


```
mkdir -p /home/ark/edgeyolo/results
scp -r out/bin out/models ark@<target-ip>:/home/ark/edgeyolo/

```

### run

```
/home/ark/edgeyolo/bin/edge_yolo_stub \
  --param /home/ark/edgeyolo/models/yolov5n.opt.param \
  --bin   /home/ark/edgeyolo/models/yolov5n.opt.bin \
  --input /roms/photos \
  --output /home/ark/edgeyolo/results \
  --input-blob in0 \
  --output-blob out0

```