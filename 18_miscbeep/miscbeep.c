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
#include <linux/miscdevice.h>

#define MISCBEEP_NAME		"miscbeep"
#define MISCBEEP_MINOR		144
#define BEEPOFF 			0
#define BEEPON 				1

/* 设备结构体 */
struct miscbeep_dev {
    struct device_node *nd;
    int beep_gpio;
};

static struct miscbeep_dev miscbeep;

static int miscbeep_open(struct inode *inode, struct file *filp)
{
	filp->private_data = &miscbeep; /* 设置私有数据 */
	return 0;
}

static ssize_t miscbeep_write(struct file *filp, const char __user *buf, size_t cnt, loff_t *offt)
{
	int ret = 0;
	unsigned char databuf[1] = { 0 };
	struct miscbeep_dev *dev = filp->private_data;

    if (cnt != 1) {
        return -EINVAL;
    }

	ret = copy_from_user(databuf, buf, cnt);
	if(ret < 0) {
		printk("kernel write failed!\r\n");
		return -EFAULT;
	}

	if(databuf[0] == BEEPON) {	
		gpio_set_value(dev->beep_gpio, 0);	/* 打开蜂鸣器 */
	} else if(databuf[0] == BEEPOFF) {
		gpio_set_value(dev->beep_gpio, 1);	/* 关闭蜂鸣器 */
	}

	return cnt;
}

static struct file_operations miscbeep_fops = {
    .owner = THIS_MODULE,
    .open = miscbeep_open,
    .write = miscbeep_write,
};

static struct miscdevice beep_miscdev = {
	.minor = MISCBEEP_MINOR,
	.name = MISCBEEP_NAME,
	.fops = &miscbeep_fops,
};

static int miscbeep_probe(struct platform_device *dev)
{
    int ret = 0;

    printk("beep driver and device was matched!\n");

    /* 获取设备树节点 */
    miscbeep.nd = dev->dev.of_node;

    /* 获取GPIO */
    miscbeep.beep_gpio = of_get_named_gpio(miscbeep.nd, "beep-gpios", 0);
    if (miscbeep.beep_gpio < 0) {
        printk("can't get beep-gpio\n");
        return -EINVAL;
    }

    /* 申请GPIO */
    ret = gpio_request(miscbeep.beep_gpio, "beep-gpio");
    if (ret) {
        printk("gpio_request failed.\n");
        return -EINVAL;
    }

    /* 设置GPIO5_IO01为输出，输出高电平（关闭beep） */
    ret = gpio_direction_output(miscbeep.beep_gpio, 1);
    if (ret < 0) {
        printk("can't set gpio!\n");
        ret = -EFAULT;
        goto fail_setoutput;
    }

    /* 注册MISC设备 */
    ret = misc_register(&beep_miscdev);
    if (ret < 0) {
        printk("misc device register failed!\n");
        ret = -EFAULT;
        goto fail_setoutput;
    }

    return 0;
fail_setoutput:
    gpio_free(miscbeep.beep_gpio);
    return ret;
}

static int miscbeep_remove(struct platform_device *dev)
{
    /* 关闭beep */
    gpio_set_value(miscbeep.beep_gpio, 1);

    /* 释放GPIO */
    gpio_free(miscbeep.beep_gpio);

    /* 注销MISC设备 */
    misc_deregister(&beep_miscdev);

    return 0;
}

static const struct of_device_id beep_of_match[] = {
    { .compatible = "alientek,beep" },
    { /* Sentinel */ },
};

/* platform */
static struct platform_driver miscbeep_driver = {
    .driver = {
        .name = "perry-beep",
        .of_match_table = beep_of_match,    /* 设备树匹配表 */
    },
    .probe = miscbeep_probe,
    .remove = miscbeep_remove,
};

static int __init miscbeep_init(void)
{
    platform_driver_register(&miscbeep_driver);
    return 0;
}

static void __exit miscbeep_exit(void)
{
    platform_driver_unregister(&miscbeep_driver);
}

module_init(miscbeep_init);
module_exit(miscbeep_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
