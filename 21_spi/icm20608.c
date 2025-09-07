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

static int icm20608_probe(struct spi_device *spi)
{
    int ret = 0;

    printk("icm20608 probe\n");

    return ret;
}

static int icm20608_remove(struct spi_device *spi)
{
    int ret = 0;

    printk("icm20608 remove\n");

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
