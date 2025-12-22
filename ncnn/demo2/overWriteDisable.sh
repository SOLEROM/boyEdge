#!/bin/bash
cd /home/ark/model
mkdir /dev/shm/in
mkdir /dev/shm/out


while true; do
    ## get frame 
    ffmpeg -y -f video4linux2 -video_size 640x480 -input_format mjpeg -i /dev/video0 -frames:v 1 /dev/shm/in/snapshot.jpg
    ## if need to show what got
    # ffmpeg -y -i /dev/shm/in/snapshot.jpg -vf "scale=640:480,format=bgra" -f rawvideo -pix_fmt bgra /dev/shm/frame.bgra
    # dd if=/dev/shm/frame.bgra of=/dev/fb0 bs=1228800 count=1 status=none

    ## run anal
    ./out/bin/edge_yolo_stub \
    --param ./out/models/yolov5s.opt.param \
    --bin   ./out/models/yolov5s.opt.bin \
    --input  /dev/shm/in/ \
    --output /dev/shm/out \
    --conf 0.4 \
    --nms 0.45 \
    --size 640 \
    --threads 4

    ## display result
    ffmpeg -y -i /dev/shm/out/snapshot.jpg -vf "scale=640:480,format=bgra" -f rawvideo -pix_fmt bgra /dev/shm/frame.bgra
    dd if=/dev/shm/frame.bgra of=/dev/fb0 bs=1228800 count=1 status=none

done


