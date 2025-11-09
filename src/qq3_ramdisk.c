#include"types.h"
#include"qq3_ramdisk.h"
#include"qq3_page.h"

static char *ramdisk_base = (char *)RAM_DISK_BASE;
void ramdisk_read_page(int pgoff, char *rbuf){
	char *r = ramdisk_base + PAGE_SIZE * pgoff;
	memmove(rbuf, r, PAGE_SIZE);
}

void ramdisk_write_page(int pgoff, char *wbuf){
	char *w = ramdisk_base + PAGE_SIZE *pgoff;
	memmove(w, wbuf, PAGE_SIZE);
}
