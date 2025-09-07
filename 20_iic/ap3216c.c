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
#include <linux/i2c.h>  // 添加头文件
#include <linux/delay.h>
#include "ap3216creg.h"

#define AP3216C_CNT 1
#define AP3216C_NAME "ap3216c"

struct ap3216c_dev {
    int major;
    int minor;
    dev_t devid;
    struct cdev cdev;
    struct class *class;
    struct device *device;
    void *private_data;
    u16 ir, als, ps;
};

static struct ap3216c_dev ap3216cdev;

/* 读取AP3216C的N个寄存器值 */
static int ap3216c_read_regs(struct ap3216c_dev *dev, u8 reg, void *val, int len)
{
    struct i2c_client* client = (struct i2c_client*)dev->private_data;
    struct i2c_msg msg[2];
    
    msg[0].addr = client->addr;
    msg[0].flags = 0;   /* 0写1读，和I2C的定义一样 */
    msg[0].buf = &reg;  /* 发送的数据，也就是寄存器地址 */
    msg[0].len = 1; /* 发送的数据长度 */

    msg[1].addr = client->addr;
    msg[1].flags = I2C_M_RD;   /* 0写1读，和I2C的定义一样 */
    msg[1].buf = val;  /* 读取的数据缓冲区 */
    msg[1].len = len;   /* 读取的数据长度 */

    // 返回的是成功的msg的数量
    return i2c_transfer(client->adapter, msg, 2);    // 2是msg的数量
}

/* 向AP3216C写N个寄存器值 */
static int ap3216c_write_regs(struct ap3216c_dev *dev, u8 reg, u8 *buf, u8 len)
{
    struct i2c_client* client = (struct i2c_client*)dev->private_data;
    struct i2c_msg msg;
    u8 b[256];

    b[0] = reg;
    memcpy(&b[1], buf, len);
    
    msg.addr = client->addr;
    msg.flags = 0;   /* 写 */
    msg.buf = b;  /* 发送的数据 */
    msg.len = len + 1;  /* 发送的数据长度 */

    // 返回的是成功的msg的数量
    return i2c_transfer(client->adapter, &msg, 1);  // 1个msg
}

/* 读取AP3216C的1个寄存器值 */
static u8 ap3216c_read_reg(struct ap3216c_dev *dev, u8 reg)
{
    u8 data = 0;
    ap3216c_read_regs(dev, reg, &data, 1);
    return data;
}

static void ap3216c_write_reg(struct ap3216c_dev *dev, u8 reg, u8 data)
{
    ap3216c_write_regs(dev, reg, &data, 1);
}

/* AP3216C数据读取 */
void ap3216c_readdata(struct ap3216c_dev *dev)
{
    u8 buf[6];
    u8 i;

	/* 循环读取所有传感器数据 */
    for(i = 0; i < 6; i++)	
    {
        buf[i] = ap3216c_read_reg(dev, AP3216C_IRDATALOW + i);
    }

    if(buf[0] & 0X80) 	/* IR_OF位为1,则数据无效 */
		dev->ir = 0;					
	else 				/* 读取IR传感器的数据 */
		dev->ir = ((u16)buf[1] << 2) | (buf[0] & 0X03); 			
	
	dev->als = ((u16)buf[3] << 8) | buf[2];	/* 读取ALS传感器的数据 */  

    if(buf[4] & 0x40)	/* IR_OF位为1,则数据无效 */
		dev->ps = 0;    													
	else 				/* 读取PS传感器的数据 */
		dev->ps = ((u16)(buf[5] & 0X3F) << 4) | (buf[4] & 0X0F); 	
}

static int ap3216c_open(struct inode *inode, struct file *filp)
{
    u8 value = 0;

    filp->private_data = &ap3216cdev;

    /* 初始化AP3216C */
    ap3216c_write_reg(&ap3216cdev, AP3216C_SYSTEMCONG, 0x4);    // 复位
    mdelay(50);
    ap3216c_write_reg(&ap3216cdev, AP3216C_SYSTEMCONG, 0x3);    // 复位

    value = ap3216c_read_reg(&ap3216cdev, AP3216C_SYSTEMCONG);
    printk("AP3216C_SYSTEMCONG=%#x\n", value);  //# 自动显示0x

    return 0;
}

static int ap3216c_release(struct inode *inode, struct file *filp)
{
    printk("ap3216c_release\n");
    return 0;
}

static ssize_t ap3216c_read(struct file *filp, char __user *buf,     
                               size_t cnt, loff_t *offt)
{
    long err = 0;
    u16 data[3];
    struct ap3216c_dev* dev = (struct ap3216c_dev*)filp->private_data;

    printk("ap3216c_read\n");

    /* 向应用返回AP3216C的原始数据 */
    ap3216c_readdata(dev);
    data[0] = dev->ir;
    data[1] = dev->als;
    data[2] = dev->ps;

    err = copy_to_user(buf, data, sizeof(data));
    return 0;
}

/* 字符设备操作集合 */
static struct file_operations ap3216c_fops = { 
    .owner = THIS_MODULE,
    .open = ap3216c_open,
    .release = ap3216c_release,
    .read = ap3216c_read,
};

static int ap3216c_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
    int ret = 0;

    printk("ap3216c_probe.\n");

    /* 注册设备号 */
    ap3216cdev.major = 0;   // 由系统分配主设备号
    if (ap3216cdev.major) { /* 如果是给定主设备号，当前为冗余代码 */
        ap3216cdev.devid = MKDEV(ap3216cdev.major, 0);
        ret = register_chrdev_region(ap3216cdev.devid, AP3216C_CNT, AP3216C_NAME);
    } else {    /* 没有给定主设备号，由系统分配 */
        ret = alloc_chrdev_region(&ap3216cdev.devid, 0, AP3216C_CNT, AP3216C_NAME);
    }
    if (ret < 0) {
        printk("alloc_chrdev_region failed.\n");
		return ret;
    }
    ap3216cdev.major = MAJOR(ap3216cdev.devid);
    ap3216cdev.minor = MINOR(ap3216cdev.devid);
    printk("major = %d, minor = %d\n", ap3216cdev.major, ap3216cdev.minor);

    /* 添加字符设备 */
    ap3216cdev.cdev.owner = THIS_MODULE;
    cdev_init(&ap3216cdev.cdev, &ap3216c_fops);
    ret = cdev_add(&ap3216cdev.cdev, ap3216cdev.devid, AP3216C_CNT);
    if (ret < 0) {
        printk("cdev_add failed.\n");
        goto fail_cdev;
    }

    /* 创建类 */
    ap3216cdev.class = class_create(THIS_MODULE, AP3216C_NAME);
    if (IS_ERR(ap3216cdev.class)) {
        ret = PTR_ERR(ap3216cdev.class);
        printk("class_create failed.\n");
        goto fail_class;
    }

    /* 创建设备 */
    ap3216cdev.device = device_create(ap3216cdev.class, NULL, ap3216cdev.devid, NULL, AP3216C_NAME);
    if (IS_ERR(ap3216cdev.device)) {
        ret = PTR_ERR(ap3216cdev.device);
        printk("device_create failed.\n");
        goto fail_device;
    }

    ap3216cdev.private_data = client;
    return 0;

// fail_finddts:
//     /* 销毁设备 */
//     device_destroy(ap3216cdev.class, ap3216cdev.devid);
fail_device:
    /* 销毁类 */
    class_destroy(ap3216cdev.class);
fail_class:
    /* 删除字符设备 */
    cdev_del(&ap3216cdev.cdev);
fail_cdev:
    /* 释放设备号 */
    unregister_chrdev_region(ap3216cdev.devid, AP3216C_CNT);
    return ret;
}

static int ap3216c_remove(struct i2c_client *client)
{
    printk("ap3216c_remove.\n");

    /* 销毁设备 */
    device_destroy(ap3216cdev.class, ap3216cdev.devid);
    /* 销毁类 */
    class_destroy(ap3216cdev.class);
    /* 删除字符设备 */
    cdev_del(&ap3216cdev.cdev);
    /* 释放设备号 */
    unregister_chrdev_region(ap3216cdev.devid, AP3216C_CNT);

    return 0;
}

/* 传统的匹配表 */
static struct i2c_device_id ap3216c_id[] = {
    { "alientek,ap3216c", 0 },
    {}
};

/* 设备树匹配表 */
static struct of_device_id ap3216c_of_match[] = {
    { .compatible = "alientek,ap3216c" },
    {}
};

static struct i2c_driver ap3216c_driver = {
    .probe = ap3216c_probe,
    .remove = ap3216c_remove,
    .driver = {
        .name = "ap3216c",
        .owner = THIS_MODULE,
        .of_match_table = of_match_ptr(ap3216c_of_match),
    },
    .id_table = ap3216c_id,
};

static int __init ap3216c_init(void)
{
    int ret = 0;

    ret = i2c_add_driver(&ap3216c_driver);

    return ret;
}

static void __exit ap3216c_exit(void)
{
    i2c_del_driver(&ap3216c_driver);
}

module_init(ap3216c_init);
module_exit(ap3216c_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
