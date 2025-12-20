


https://docs.ultralytics.com/modes/export/

## yolo5 

```
# Clone the YOLOv5 repository
git clone https://github.com/ultralytics/yolov5

# Navigate to the cloned directory
cd yolov5

# Install required packages
pip install -r requirements.txt

# Export the model to ONNX format
yolov5/export.py 

python export.py --weights yolov5s.pt --include torchscript onnx

```

```
yolov5s.pt is the 'small' model, the second-smallest model available. Other options are yolov5n.pt, yolov5m.pt, yolov5l.pt and yolov5x.pt, along with their P6 counterparts i.e. yolov5s6.pt
```