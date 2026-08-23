#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>   // struct file
#include <linux/uaccess.h>  // copy_to_user
#include <linux/cdev.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/spi/spi.h>  // 添加头文件
#include <linux/delay.h>
#include <linux/regmap.h>
#include "icm20608reg.h"

#define ICM20608_CNT 1
#define ICM20608_NAME "icm20608"

struct icm20608_dev {
    int major;
    int minor;
    dev_t devid;
    struct cdev cdev;
    struct class *class;
    struct device *device;
    signed int gyro_x_adc;		/* 陀螺仪X轴原始值 	 */
	signed int gyro_y_adc;		/* 陀螺仪Y轴原始值		*/
	signed int gyro_z_adc;		/* 陀螺仪Z轴原始值 		*/
	signed int accel_x_adc;		/* 加速度计X轴原始值 	*/
	signed int accel_y_adc;		/* 加速度计Y轴原始值	*/
	signed int accel_z_adc;		/* 加速度计Z轴原始值 	*/
	signed int temp_adc;		/* 温度原始值 			*/

    struct regmap *regmap;  /* regmap结构体指针 */
};

struct icm20608_dev icm20608dev;

/* ICM20608的regmap配置: 寄存器地址/值均为8位, 读操作最高位置1 */
static const struct regmap_config icm20608_regmap_config = {
    .reg_bits = 8,
    .val_bits = 8,
    .read_flag_mask = 0x80,
};

static u8 icm20608_read_onereg(struct icm20608_dev *dev, u8 reg)
{
    unsigned int data = 0;

    regmap_read(dev->regmap, reg, &data);
    return (u8)data;
}

static void icm20608_write_onereg(struct icm20608_dev *dev, u8 reg, u8 value)
{
    (void)regmap_write(dev->regmap, reg, value);
}

void icm20608_readdata(struct icm20608_dev *dev)
{
	unsigned char data[14] = { 0 };
    (void)regmap_bulk_read(dev->regmap, ICM20_ACCEL_XOUT_H, data, 14);

	dev->accel_x_adc = (signed short)((data[0] << 8) | data[1]); 
	dev->accel_y_adc = (signed short)((data[2] << 8) | data[3]); 
	dev->accel_z_adc = (signed short)((data[4] << 8) | data[5]); 
	dev->temp_adc    = (signed short)((data[6] << 8) | data[7]); 
	dev->gyro_x_adc  = (signed short)((data[8] << 8) | data[9]); 
	dev->gyro_y_adc  = (signed short)((data[10] << 8) | data[11]);
	dev->gyro_z_adc  = (signed short)((data[12] << 8) | data[13]);
}

void icm20608_reginit(struct icm20608_dev *dev)
{
    u8 value = 0;
    
    icm20608_write_onereg(dev, ICM20_PWR_MGMT_1, 0x80);     // 复位，复位后为0x40，睡眠模式
    mdelay(50);
    icm20608_write_onereg(dev, ICM20_PWR_MGMT_1, 0x01);     // 关闭睡眠，自动选择时钟
    mdelay(50);

    value = icm20608_read_onereg(dev, ICM20_WHO_AM_I);
    printk("ICM20608 ID = %#X\n", value);

    value = icm20608_read_onereg(dev, ICM20_PWR_MGMT_1);
    printk("ICM20_PWR_MGMT_1 = %#X\n", value);

    icm20608_write_onereg(dev, ICM20_SMPLRT_DIV, 0x00); 	/* 输出速率是内部采样率				*/
	icm20608_write_onereg(dev, ICM20_GYRO_CONFIG, 0x18); 	/* 陀螺仪±2000dps量程 				*/
	icm20608_write_onereg(dev, ICM20_ACCEL_CONFIG, 0x18); 	/* 加速度计±16G量程 					*/
	icm20608_write_onereg(dev, ICM20_CONFIG, 0x04); 		/* 陀螺仪低通滤波BW=20Hz 				*/
	icm20608_write_onereg(dev, ICM20_ACCEL_CONFIG2, 0x04); /* 加速度计低通滤波BW=21.2Hz 			*/
	icm20608_write_onereg(dev, ICM20_PWR_MGMT_2, 0x00); 	/* 打开加速度计和陀螺仪所有轴 			*/
	icm20608_write_onereg(dev, ICM20_LP_MODE_CFG, 0x00); 	/* 关闭低功耗 						*/
	icm20608_write_onereg(dev, ICM20_FIFO_EN, 0x00);		/* 关闭FIFO						*/
}

static int icm20608_open(struct inode *inode, struct file *filp)
{
    filp->private_data = &icm20608dev; /* 设置私有数据 */
	return 0;
}

static int icm20608_release(struct inode *inode, struct file *filp)
{
    return 0;
}

static ssize_t icm20608_read(struct file *filp, char __user *buf,     
                               size_t cnt, loff_t *offt)
{
    signed int data[7];
	struct icm20608_dev *dev = (struct icm20608_dev *)filp->private_data;

	icm20608_readdata(dev);
	data[0] = dev->gyro_x_adc;
	data[1] = dev->gyro_y_adc;
	data[2] = dev->gyro_z_adc;
	data[3] = dev->accel_x_adc;
	data[4] = dev->accel_y_adc;
	data[5] = dev->accel_z_adc;
	data[6] = dev->temp_adc;
	if (copy_to_user(buf, data, sizeof(data)))
		return -EFAULT;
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

    /* 初始化spi_device */
    spi->mode = SPI_MODE_0;
    spi_setup(spi);

    /* 初始化regmap, 使用devm_版本, probe失败或remove时自动释放 */
    icm20608dev.regmap = devm_regmap_init_spi(spi, &icm20608_regmap_config);
    if (IS_ERR(icm20608dev.regmap)) {
        ret = PTR_ERR(icm20608dev.regmap);
        printk("devm_regmap_init_spi failed.\n");
        goto fail_device;
    }

    /* 初始化icm_20608芯片 */
    icm20608_reginit(&icm20608dev);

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
    printk("icm20608 remove\n");

    /* 销毁设备 */
    device_destroy(icm20608dev.class, icm20608dev.devid);
    /* 销毁类 */
    class_destroy(icm20608dev.class);
    /* 删除字符设备 */
    cdev_del(&icm20608dev.cdev);
    /* 释放设备号 */
    unregister_chrdev_region(icm20608dev.devid, ICM20608_CNT);
    /* regmap使用devm_版本, 无需手动释放 */

    return 0;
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
