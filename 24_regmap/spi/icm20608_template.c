#include <linux/module.h>
#include <linux/kernel.h>
// #include <linux/init.h>
#include <linux/fs.h>   // struct file
#include <linux/uaccess.h>  // copy_to_user
// #include <linux/io.h>
#include <linux/cdev.h>
// #include <linux/device.h>
// #include <linux/string.h>
// #include <linux/of.h>
// #include <linux/of_gpio.h>
// #include <linux/of_address.h>
// #include <linux/of_irq.h>
// #include <linux/slab.h>
// #include <linux/interrupt.h>
// #include <linux/input.h>
#include <linux/spi/spi.h>  // 添加头文件
#include <linux/delay.h>

#define ICM20608_CNT 1
#define ICM20608_NAME "ap3216c"

struct icm20608_dev {
    int major;
    int minor;
    dev_t devid;
    struct cdev cdev;
    struct class *class;
    struct device *device;
    void *private_data;
};

struct icm20608_dev icm20608dev;

static int icm20608_open(struct inode *inode, struct file *filp)
{
    return 0;
}

static int icm20608_release(struct inode *inode, struct file *filp)
{
    return 0;
}

static ssize_t icm20608_read(struct file *filp, char __user *buf,     
                               size_t cnt, loff_t *offt)
{
    return 0;
}

/* 字符设备操作集合 */
static struct file_operations icm20608_fops = { 
    .owner = THIS_MODULE,
    .open = icm20608_open,
    .release = icm20608_release,
    .read = icm20608_read,
};

static int icm20608_probe(struct spi_device *spi)
{
    int ret = 0;

    printk("icm20608 probe\n");

    /* 注册设备号 */
    icm20608dev.major = 0;   // 由系统分配主设备号
    if (icm20608dev.major) { /* 如果是给定主设备号，当前为冗余代码 */
        icm20608dev.devid = MKDEV(icm20608dev.major, 0);
        ret = register_chrdev_region(icm20608dev.devid, ICM20608_CNT, ICM20608_NAME);
    } else {    /* 没有给定主设备号，由系统分配 */
        ret = alloc_chrdev_region(&icm20608dev.devid, 0, ICM20608_CNT, ICM20608_NAME);
    }
    if (ret < 0) {
        printk("alloc_chrdev_region failed.\n");
		return ret;
    }
    icm20608dev.major = MAJOR(icm20608dev.devid);
    icm20608dev.minor = MINOR(icm20608dev.devid);
    printk("major = %d, minor = %d\n", icm20608dev.major, icm20608dev.minor);

    /* 添加字符设备 */
    icm20608dev.cdev.owner = THIS_MODULE;
    cdev_init(&icm20608dev.cdev, &icm20608_fops);
    ret = cdev_add(&icm20608dev.cdev, icm20608dev.devid, ICM20608_CNT);
    if (ret < 0) {
        printk("cdev_add failed.\n");
        goto fail_cdev;
    }

    /* 创建类 */
    icm20608dev.class = class_create(THIS_MODULE, ICM20608_NAME);
    if (IS_ERR(icm20608dev.class)) {
        ret = PTR_ERR(icm20608dev.class);
        printk("class_create failed.\n");
        goto fail_class;
    }

    /* 创建设备 */
    icm20608dev.device = device_create(icm20608dev.class, NULL, icm20608dev.devid, NULL, ICM20608_NAME);
    if (IS_ERR(icm20608dev.device)) {
        ret = PTR_ERR(icm20608dev.device);
        printk("device_create failed.\n");
        goto fail_device;
    }

    icm20608dev.private_data = spi;
    return 0;

fail_device:
    /* 销毁类 */
    class_destroy(icm20608dev.class);
fail_class:
    /* 删除字符设备 */
    cdev_del(&icm20608dev.cdev);
fail_cdev:
    /* 释放设备号 */
    unregister_chrdev_region(icm20608dev.devid, ICM20608_CNT);
    return ret;
}

static int icm20608_remove(struct spi_device *spi)
{
    int ret = 0;

    printk("icm20608 remove\n");

    /* 销毁设备 */
    device_destroy(icm20608dev.class, icm20608dev.devid);
    /* 销毁类 */
    class_destroy(icm20608dev.class);
    /* 删除字符设备 */
    cdev_del(&icm20608dev.cdev);
    /* 释放设备号 */
    unregister_chrdev_region(icm20608dev.devid, ICM20608_CNT);

    return ret;
}

/* 传统匹配 */
struct spi_device_id icm20608_id[] = {
    { "alientek,icm20608", 0 },
    {}
};

/* 设备树匹配 */
static const struct of_device_id icm20608_of_match[] = {
    { .compatible = "alientek,icm20608" },
    {}
};

/* spi driver */
struct spi_driver icm20608_driver = {
    .probe = icm20608_probe,
    .remove = icm20608_remove,
    .driver = {
        .name = "icm20608",
        .owner = THIS_MODULE,
        .of_match_table = icm20608_of_match,
    },
    .id_table = icm20608_id,
};

static int __init icm20608_init(void)
{
    int ret = 0;

    ret = spi_register_driver(&icm20608_driver);

    return ret;
}

static void __exit icm20608_exit(void)
{
    spi_unregister_driver(&icm20608_driver);
}

module_init(icm20608_init);
module_exit(icm20608_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
