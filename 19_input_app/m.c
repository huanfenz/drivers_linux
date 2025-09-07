#include "stdio.h"
#include "unistd.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "fcntl.h"
#include "stdlib.h"
#include "string.h"
#include <sys/ioctl.h>
#include <linux/input.h>

/* input_event 结构体变量 */
static struct input_event inputevent;

int main(int argc, char *argv[]) 
{ 
    int fd = 0;
    int ret = 0;
    char *filename;

    if (argc != 2) {
        printf("need 1 param.\n");
        return -1;
    }

    filename = argv[1];
    
    /* 打开led驱动 */
    fd = open(filename, O_RDWR);
    if (fd < 0) {
        printf("open %s failed.\n", argv[1]);
        return -1;
    }

    while (1) {
        ret = read(fd, &inputevent, sizeof(struct input_event));
        if (ret > 0) {  /* 数据读取成功 */
            switch (inputevent.type) {
                case EV_KEY:
                    if (inputevent.code < BTN_MISC) {
                        printf("key %d %s\n", inputevent.code, inputevent.value ? "press" : "release");
                    } else {
                        printf("button %d %s\n", inputevent.code, inputevent.value ? "press" : "release");
                    }
                    break;
                case EV_SYN:
                    break;
                case EV_REL:
                    break;
                case EV_ABS:
                    break;
            }
        } else {
            printf("read data failed.\n");
        }
    }

    close(fd);
    return 0;
}
