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

int main(int argc, char *argv[]) 
{ 
    fd_set readfds;
    struct timeval timeout;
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
        FD_ZERO(&readfds);
        FD_SET(fd, &readfds);

        timeout.tv_sec = 0;
        timeout.tv_usec = 5000000; /* 500ms */
        ret = select(fd + 1, &readfds, NULL, NULL, &timeout);
        switch (ret)
        {
            case 0: /* 超时 */
                break;
            case -1: /* 错误 */
                break;
            default: /* 可以读取 */
                if (FD_ISSET(fd, &readfds)) {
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
    }

    close(fd);
    return 0;
}
