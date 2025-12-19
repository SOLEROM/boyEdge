
https://github.com/christianhaitian/arkos/wiki/Building => Click here for the RG351P/M :
https://github.com/lualiliu/RG351P-linux


# target user space additions

sudo apt-get install wireless-tools

* scan with old tools (no support for iw)

sudo ifconfig wlan0 up
sudo iwconfig wlan0
sudo iwlist wlan0 scan
