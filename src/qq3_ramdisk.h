#ifndef QQ3_RAMDISK
#define QQ3_RAMDISK

#define RAM_DISK_BASE  (0x80000000 + PHYSTOP_NORMAL)
#define RMA_DISK_SIZE ( 50*1024*1024)
#define RAMDISK_END (RAM_DISK_BASE + RAM_DISK_SIZE)

void ramdisk_read_page(int pgoff, char *rbuf);
void ramdisk_write_page(int pgoff, char *wbuf);

#endif
