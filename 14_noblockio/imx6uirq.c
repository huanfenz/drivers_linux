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
#include <linux/wait.h>
#include <linux/ide.h>
#include <linux/poll.h>

#define DRIVER_CNT 1
#define DRIVER_NAME "imx6uirq"
#define KEY_NUM  1
#define KEY0VALUE 0x01
#define INVAKEY 0xFF

/* key 结构体 */
struct irq_keydesc {
    int gpio;               /* io编号 */
    int irqnum;             /* 中断号 */
    unsigned char value;    /* 键值 */
    char name[10];          /* 名字 */
    irqreturn_t (*handler)(int, void*);  /* 中断处理函数 */
};

/* 设备结构体 */
struct imx6uirq_dev {
    dev_t devid;
    int major;
    int minor;
    struct cdev cdev;       /* 字符设备 */
    struct class *class;    /* 类 */
    struct device *device;  /* 设备 */
    struct device_node *nd; /* 设备节点 */
    struct irq_keydesc irqkey[KEY_NUM];
    struct timer_list timer;

    atomic_t keyvalue;
    atomic_t releasekey;

    wait_queue_head_t r_wait;   /* 读等待队列头 */
};

struct imx6uirq_dev imx6uirq;

static int driver_open(struct inode *inode, struct file *filp)
{
    filp->private_data = &imx6uirq;
    return 0;
}

static ssize_t driver_read(struct file *filp, char __user *buf,     
                               size_t cnt, loff_t *offt)
{
    int ret = 0;
    unsigned char keyvalue;
    unsigned char releasekey;
    struct imx6uirq_dev *dev = filp->private_data;

    if (filp->f_flags & O_NONBLOCK) {   // 非阻塞
        if (atomic_read(&dev->releasekey) == 0) {
            return -EAGAIN;
        }
    } else {    // 阻塞
        /* 等待事件 */
        wait_event_interruptible(dev->r_wait, atomic_read(&dev->releasekey));
    }

    keyvalue = atomic_read(&dev->keyvalue);
    releasekey = atomic_read(&dev->releasekey);
    
    if (releasekey) {   /* 有效按键 */
        if (keyvalue & 0x80) {
            keyvalue &= ~0x80;
            ret = copy_to_user(buf, &keyvalue, sizeof(keyvalue));
        } else {
            ret = -EINVAL;
            goto data_error;
        }
        atomic_set(&dev->releasekey, 0);    /* 按下标志清0 */
    } else {
        ret = -EINVAL;
        goto data_error;
    }

    return 0;

data_error:
    return ret;
}

static ssize_t driver_write(struct file *filp, const char __user *buf,  
                                size_t cnt, loff_t *offt)
{
    return 0;
}

static int driver_release(struct inode *inode, struct file *filp)
{
    return 0;
}

static unsigned int driver_poll(struct file *filp, struct poll_table_struct *wait)
{
    int mask = 0;
    struct imx6uirq_dev *dev = filp->private_data;

    // 将调用 poll 的进程加入 wait_address 对应的等待队列中。
    poll_wait(filp, &dev->r_wait, wait);

    /* 是否可读 */
    if (atomic_read(&dev->releasekey)) {    // 按键按下，可读
        mask = POLLIN | POLLRDNORM; // 返回POLLIN
    }

    return mask;
}

/* 字符设备操作集合 */
static struct file_operations key_fops = { 
    .owner = THIS_MODULE,
    .open = driver_open, 
    .read = driver_read, 
    .write = driver_write, 
    .release = driver_release, 
    .poll = driver_poll,
};

static irqreturn_t key0_handler(int irq, void *dev_id)
{
    struct imx6uirq_dev* dev = dev_id;

    dev->timer.data = (volatile unsigned long)dev_id;
    mod_timer(&dev->timer, jiffies + msecs_to_jiffies(20)); /* 10ms定时 */

    return IRQ_HANDLED;
}

static void timer_func(unsigned long arg)
{
    int value = 0;
    struct imx6uirq_dev* dev = (struct imx6uirq_dev*)arg;

    value = gpio_get_value(dev->irqkey[0].gpio);
    if (value == 0) {   // 按下
        atomic_set(&dev->keyvalue, dev->irqkey[0].value);
    } else if (value == 1) {
        atomic_set(&dev->keyvalue, 0x80 | (dev->irqkey[0].value));
        atomic_set(&dev->releasekey, 1);    /* 完成的按键过程 */
    }

    /* 唤醒进程 */
    if (atomic_read(&dev->releasekey)) {
        wake_up_interruptible(&dev->r_wait);
    }
}

/* 按键初始化 */
static int keyio_init(struct imx6uirq_dev *dev)
{
    int ret = 0;
    int i = 0;

    /* 按键初始化 */
    dev->nd = of_find_node_by_path("/key");
    if (dev->nd == NULL) {
        ret = -EINVAL;
        goto fail_nd;
    }

    for (i = 0; i < KEY_NUM; i++) {
        dev->irqkey[i].gpio = of_get_named_gpio(dev->nd, "key-gpios", i);
    }

    for (i = 0; i < KEY_NUM; i++) {
        memset(dev->irqkey[i].name, 0, sizeof(dev->irqkey[i].name));
        sprintf(dev->irqkey[i].name, "KEY%d", i);
        gpio_request(dev->irqkey[i].gpio, dev->irqkey[i].name);
        gpio_direction_input(dev->irqkey[i].gpio);
        
        dev->irqkey[i].irqnum = gpio_to_irq(dev->irqkey[i].gpio);   /* 获取中断号 */
    }

    dev->irqkey[0].handler = key0_handler;
    dev->irqkey[0].value = KEY0VALUE;

    /* 按键中断初始化 */
    for (i = 0; i < KEY_NUM; i++) {
        ret = request_irq(dev->irqkey[i].irqnum, dev->irqkey[i].handler,
                IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                dev->irqkey[i].name, &imx6uirq);
        if (ret < 0) {
            printk("irq %d request failed!\n", dev->irqkey[i].irqnum);
            goto fail_irq;
        }
    }

    /* 初始化定时器 */
    init_timer(&dev->timer);
    dev->timer.function = timer_func;

    /* 等待队列头初始化 */
    init_waitqueue_head(&imx6uirq.r_wait);
 
    return 0;
fail_irq:
    for (i = 0; i < KEY_NUM; i++) {
        gpio_free(dev->irqkey[i].gpio);
    }
fail_nd:
    return ret;
}

static int __init my_driver_init(void)
{
    int ret = 0;

    /* 注册设备号 */
    ret = alloc_chrdev_region(&imx6uirq.devid, 0, DRIVER_CNT, DRIVER_NAME);
    if (ret < 0) {
        printk("alloc_chrdev_region failed.\n");
        goto fail_devid;
    }
    imx6uirq.major = MAJOR(imx6uirq.devid);
    imx6uirq.minor = MINOR(imx6uirq.devid);
    printk("imx6uirq major = %d, minor = %d\n", imx6uirq.major, imx6uirq.minor);

    /* 添加字符设备 */
    imx6uirq.cdev.owner = THIS_MODULE;
    cdev_init(&imx6uirq.cdev, &key_fops);
    ret = cdev_add(&imx6uirq.cdev, imx6uirq.devid, DRIVER_CNT);
    if (ret < 0) {
        printk("cdev_add failed.\n");
        goto fail_cdev;
    }

    /* 创建类 */
    imx6uirq.class = class_create(THIS_MODULE, DRIVER_NAME);
    if (IS_ERR(imx6uirq.class)) {
        ret = PTR_ERR(imx6uirq.class);
        printk("class_create failed.\n");
        goto fail_class;
    }

    /* 创建设备 */
    imx6uirq.device = device_create(imx6uirq.class, NULL, imx6uirq.devid, NULL, DRIVER_NAME);
    if (IS_ERR(imx6uirq.device)) {
        ret = PTR_ERR(imx6uirq.device);
        printk("device_create failed.\n");
        goto fail_device;
    }

    /* 初始化IO */
    ret = keyio_init(&imx6uirq);
    if (ret != 0) {
        goto fail_keyinit;
    }

    /* 初始化原子变量 */
    atomic_set(&imx6uirq.keyvalue, INVAKEY);
    atomic_set(&imx6uirq.releasekey, 0);

    return 0;

fail_keyinit:
fail_device:
    /* 销毁类 */
    class_destroy(imx6uirq.class);
fail_class:
    /* 删除字符设备 */
    cdev_del(&imx6uirq.cdev);
fail_cdev:
    /* 释放设备号 */
    unregister_chrdev_region(imx6uirq.devid, DRIVER_CNT);
fail_devid:
    return ret;
}

static void __exit my_driver_exit(void)
{
    int i = 0;
    /* 释放中断 */
    for (i = 0; i < KEY_NUM; i++) {
        free_irq(imx6uirq.irqkey[i].irqnum, &imx6uirq);
    }
    /* 释放IO */
    for (i = 0; i < KEY_NUM; i++) {
        gpio_free(imx6uirq.irqkey[i].gpio);
    }

    /* 删除定时器 */
    del_timer_sync(&imx6uirq.timer);

    /* 销毁设备 */
    device_destroy(imx6uirq.class, imx6uirq.devid);
    /* 销毁类 */
    class_destroy(imx6uirq.class);
    /* 删除字符设备 */
    cdev_del(&imx6uirq.cdev);
    /* 释放设备号 */
    unregister_chrdev_region(imx6uirq.devid, DRIVER_CNT);
}

/* 模块入口与出口 */
module_init(my_driver_init);
module_exit(my_driver_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
