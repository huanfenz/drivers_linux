#include "stdio.h"
#include "unistd.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "fcntl.h"
#include "stdlib.h"
#include "string.h"
#include <sys/ioctl.h>
#include <linux/input.h>

int main(int argc, char *argv[]) 
{ 
    int fd = 0;
    int ret = 0;
    char *filename;
    __uint16_t data[3];
    __uint16_t ir, als, ps;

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

    while(1) {
        ret = read(fd, data, sizeof(data));
        if (ret == 0) {
            ir = data[0];
            als = data[1];
            ps = data[2];
            printf("AP3216C ir=%u, als=%u, ps=%u\n", ir, als, ps);
        }
        usleep(1000000); // 1s
    }

    close(fd  );
    return 0;
}
