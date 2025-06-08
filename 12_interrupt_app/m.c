#include "stdio.h"
#include "unistd.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "fcntl.h"
#include "stdlib.h"
#include "string.h"
#include <sys/ioctl.h>

#define CLOSE_CMD       _IO(0xEF, 1)            // 关闭命令
#define OPEN_CMD        _IO(0xEF, 2)            // 打开命令
#define SETPERIOD_CMD   _IOW(0xEF, 3, int)      // 设置周期

void clear_input_buffer() {
    // 清空输入缓冲区
    while (getchar() != '\n' && getchar() != EOF);
}

int main(int argc, char *argv[]) 
{ 
    int fd = 0;
    int ret = 0;
    unsigned char data;

    if (argc != 2) {
        printf("need 1 param.\n");
        return -1;
    }
    
    /* 打开led驱动 */
    fd = open(argv[1], O_RDWR);
    if (fd < 0) {
        printf("open %s failed.\n", argv[1]);
        return -1;
    }

    /* 循环读取 */
    while (1) {
        ret = read(fd, &data, sizeof(data));
        if (ret < 0) {

        } else {
            if (data) {
                printf("key value = %#x\n", data);
            }
        }
    }

    close(fd);
    return 0;
}
