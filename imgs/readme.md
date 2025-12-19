## img

Disk ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img: 15.41 GiB, 16538140672 bytes, 32301056 sectors
Units: sectors of 1 * 512 = 512 bytes
Sector size (logical/physical): 512 bytes / 512 bytes
I/O size (minimum/optimal): 512 bytes / 512 bytes
Disklabel type: dos
Disk identifier: 0xc9f931c9

Device                                        Boot    Start      End  Sectors  Size Id Type
ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img1         32768   262143   229376  112M  b W95 FAT32
ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img2        262144 30201855 29939712 14.3G 83 Linux
ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img3      30203904 32301055  2097152    1G  7 HPFS/NTFS/exFAT


sudo mount -o loop,offset=$((512 * 32768 )) ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img ./mnt1
sudo mount -o loop,offset=$((512 * 262144 )) ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img ./mnt2
sudo mount -o loop,offset=$((512 * 30203904 )) ArkOS_R35S-R36S_v2.0_11072025_MultiPanel.img ./mnt3

