#include "stdio.h"
#include "unistd.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "fcntl.h"
#include "stdlib.h"
#include "string.h"
#include <sys/ioctl.h>
#include <signal.h>
#include <fcntl.h>

#define CLOSE_CMD       _IO(0xEF, 1)            // 关闭命令
#define OPEN_CMD        _IO(0xEF, 2)            // 打开命令
#define SETPERIOD_CMD   _IOW(0xEF, 3, int)      // 设置周期

int fd;

void sigio_signal_func(int num)
{
    int err;
    unsigned int keyvalue = 0;

    err = read(fd, &keyvalue, sizeof(keyvalue));
    if (err < 0) {
        return;
    }
    
    printf("sigio signal! key value = %u\n", keyvalue);
}

int main(int argc, char *argv[]) 
{
    int ret = 0;
    unsigned char data;
    int flags = 0;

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

    /* 设置信号处理函数 */
    signal(SIGIO, sigio_signal_func);
    /* 将当前进程的进程号告诉给内核 */
    fcntl(fd, F_SETOWN, getpid());

    /* 获取文件状态标志（获取当前进程状态） */
    flags = fcntl(fd, F_GETFL); // 
    /* 设置文件状态标志，这一步，驱动程序中的 fasync 函数就会执行 */ 
    fcntl(fd, F_SETFL, flags | FASYNC);

    while(1) {
        sleep(2);
    }

    close(fd);
    return 0;
}
