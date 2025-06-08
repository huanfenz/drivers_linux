#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/io.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/string.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/slab.h>
#include <linux/interrupt.h>
#include <linux/poll.h>
#include <linux/fcntl.h>
#include <linux/ide.h>
#include <linux/platform_device.h>

#define GPIOLED_CNT 1
#define GPIOLED_NAME "gpioled2"

#define LEDOFF 0
#define LEDON 1

/* gpioled设备结构体 */
struct gpioled_dev {
    dev_t devid;
    int major;
    int minor;
    struct cdev cdev;       /* 字符设备 */
    struct class *class;    /* 类 */
    struct device *device;  /* 设备 */
    struct device_node *nd; /* 设备节点 */
    int led_gpio;
};

struct gpioled_dev gpioled;

static int gpioled_open(struct inode *inode, struct file *filp)
{
    filp->private_data = &gpioled;
    return 0;
}

static ssize_t gpioled_write(struct file *filp, const char __user *buf,  
                                size_t cnt, loff_t *offt)
{
    int ret = 0;
    uint8_t data[1];

    ret = copy_from_user(data, buf, cnt);
    if (ret < 0) {
        printk("kernel write failed.\n");
        return -1;
    }

    if (data[0] == LEDON) {
        gpio_set_value(gpioled.led_gpio, 0);
    } else if (data[0] == LEDOFF) {
        gpio_set_value(gpioled.led_gpio, 1);
    } else {
        printk("param out of range.\n");
        return -1;
    }
    
    return 0;
}

/* 字符设备操作集合 */
static struct file_operations gpioled_fops = { 
    .owner = THIS_MODULE,
    .open = gpioled_open, 
    .write = gpioled_write,
};

/* flatform驱动的probe函数，当驱动与设备匹配以后此函数就会执行 */
static int led_probe(struct platform_device *dev)
{
	int ret = 0;

	printk("led driver and device was matched!\r\n");
	
    /* 注册设备号 */
    ret = alloc_chrdev_region(&gpioled.devid, 0, GPIOLED_CNT, GPIOLED_NAME);
    if (ret < 0) {
        printk("alloc_chrdev_region failed.\n");
		return ret;
    }
    gpioled.major = MAJOR(gpioled.devid);
    gpioled.minor = MINOR(gpioled.devid);
    printk("gpioled major = %d, minor = %d\n", gpioled.major, gpioled.minor);

    /* 添加字符设备 */
    gpioled.cdev.owner = THIS_MODULE;
    cdev_init(&gpioled.cdev, &gpioled_fops);
    ret = cdev_add(&gpioled.cdev, gpioled.devid, GPIOLED_CNT);
    if (ret < 0) {
        printk("cdev_add failed.\n");
        goto fail_cdev;
    }

    /* 创建类 */
    gpioled.class = class_create(THIS_MODULE, GPIOLED_NAME);
    if (IS_ERR(gpioled.class)) {
        ret = PTR_ERR(gpioled.class);
        printk("class_create failed.\n");
        goto fail_class;
    }

    /* 创建设备 */
    gpioled.device = device_create(gpioled.class, NULL, gpioled.devid, NULL, GPIOLED_NAME);
    if (IS_ERR(gpioled.device)) {
        ret = PTR_ERR(gpioled.device);
        printk("device_create failed.\n");
        goto fail_device;
    }

    /* 获取设备节点 */
#if 0
    gpioled.nd = of_find_node_by_path("/gpioled");
    if (gpioled.nd == NULL) {
        ret = -EINVAL;
        goto fail_finddts;
    }
#endif
	gpioled.nd = dev->dev.of_node;

    /* 获取LED所对应的GPIO */
    gpioled.led_gpio = of_get_named_gpio(gpioled.nd, "led-gpios", 0);
    if (gpioled.led_gpio < 0) {
        printk("can't find led gpio\n");
        ret = -EINVAL;
        goto fail_finddts;
    }
    printk("led gpio num = %d\n", gpioled.led_gpio);

    /* 申请IO */
    ret = gpio_request(gpioled.led_gpio, "led-gpio");
    if (ret) {
        printk("gpio_request failed.\n");
        ret = -EINVAL;
        goto fail_finddts;
    }

    /* 设置为输出 */
    ret = gpio_direction_output(gpioled.led_gpio, 1);
    if (ret) {
        printk("gpio_direction_output failed.\n");
        ret = -EINVAL;
        goto fail_gpio_direction;
    }

    /* 输出低电平，点亮LED灯 */
    gpio_set_value(gpioled.led_gpio, 0);

    return 0;

fail_gpio_direction:
    /* 释放IO */
    gpio_free(gpioled.led_gpio);
fail_finddts:
    /* 销毁设备 */
    device_destroy(gpioled.class, gpioled.devid);
fail_device:
    /* 销毁类 */
    class_destroy(gpioled.class);
fail_class:
    /* 删除字符设备 */
    cdev_del(&gpioled.cdev);
fail_cdev:
    /* 释放设备号 */
    unregister_chrdev_region(gpioled.devid, GPIOLED_CNT);
    return ret;
}

/* platform驱动的remove函数，移除platform驱动的时候此函数会执行 */
static int led_remove(struct platform_device *dev)
{
	/* 关灯 */
    gpio_set_value(gpioled.led_gpio, 1);
    /* 释放IO */
    gpio_free(gpioled.led_gpio);
    /* 销毁设备 */
    device_destroy(gpioled.class, gpioled.devid);
    /* 销毁类 */
    class_destroy(gpioled.class);
    /* 删除字符设备 */
    cdev_del(&gpioled.cdev);
    /* 释放设备号 */
    unregister_chrdev_region(gpioled.devid, GPIOLED_CNT);

	return 0;
}

/* 匹配列表 */
static const struct of_device_id led_of_match[] = {
	{ .compatible = "alientek,gpioled" },
	{ /* Sentinel */ }	// 空一个是必须的
};

/* platform驱动结构体 */
static struct platform_driver led_driver = {
	.driver		= {
		.name	= "perry-led",
		.of_match_table = led_of_match,	// 设备树匹配表
	},
	.probe		= led_probe,
	.remove		= led_remove,
};

/* 驱动加载 */
static int __init leddriver_init(void)
{
    platform_driver_register(&led_driver);
    return 0;
}

/* 驱动卸载 */
static void __exit leddriver_exit(void)
{
    platform_driver_unregister(&led_driver);
}

/* 模块入口与出口 */
module_init(leddriver_init);
module_exit(leddriver_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
