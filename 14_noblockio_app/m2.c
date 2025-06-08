#include "stdio.h"
#include "unistd.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "fcntl.h"
#include "stdlib.h"
#include "string.h"
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <poll.h>

int main(int argc, char *argv[]) 
{
    struct pollfd fds;
    int fd = 0;
    int ret = 0;
    unsigned char data;

    if (argc != 2) {
        printf("need 1 param.\n");
        return -1;
    }
    
    /* 打开led驱动 */
    fd = open(argv[1], O_RDWR | O_NONBLOCK);    // 非阻塞方式打开
    if (fd < 0) {
        printf("open %s failed.\n", argv[1]);
        return -1;
    }

    /* 循环读取 */
    while (1) {
        fds.fd = fd;
        fds.events = POLLIN;
        ret = poll(&fds, 1, 500);
        switch (ret)
        {
            case 0: /* 超时 */
                break;
            case -1: /* 错误 */
                break;
            default: /* 可以读取 */
                if (fds.revents & POLLIN) {
                    ret = read(fd, &data, sizeof(data));
                    if (ret < 0) {

                    } else {
                        if (data) {
                            printf("key value = %#x\n", data);
                        }
                    }
                }
                break;
        }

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
