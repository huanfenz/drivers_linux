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
#include <linux/input.h>

#define KEYINPUT_CNT 1
#define KEYINPUT_NAME "keyinput"

#define KEY_NUM  1

/* key 结构体 */
struct irq_keydesc {
    int gpio;               /* io编号 */
    int irqnum;             /* 中断号 */
    int value;    /* 键值 */
    char name[10];          /* 名字 */
    irqreturn_t (*handler)(int, void*);  /* 中断处理函数 */
};

/* 设备结构体 */
struct keyinput_dev {
    struct device_node *nd; /* 设备节点 */
    struct irq_keydesc irqkey[KEY_NUM];
    struct timer_list timer;

    struct input_dev *inputdev; /* 输入设备 */
};

struct keyinput_dev keyinput;

static irqreturn_t key0_handler(int irq, void *dev_id)
{
    struct keyinput_dev* dev = dev_id;

    dev->timer.data = (volatile unsigned long)dev_id;
    mod_timer(&dev->timer, jiffies + msecs_to_jiffies(20)); /* 10ms定时 */

    return IRQ_HANDLED;
}

static void timer_func(unsigned long arg)
{
    int value = 0;
    struct keyinput_dev* dev = (struct keyinput_dev*)arg;

    value = gpio_get_value(dev->irqkey[0].gpio);
    if (value == 0) {   // 按下
        /* 上报按键值 */
        input_event(dev->inputdev, EV_KEY, KEY_0, 1);
        input_sync(dev->inputdev);
    } else if (value == 1) {
        input_event(dev->inputdev, EV_KEY, KEY_0, 0);
        input_sync(dev->inputdev);
    }
}

/* 按键初始化 */
static int keyio_init(struct keyinput_dev *dev)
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
    dev->irqkey[0].value = KEY_0;

    /* 按键中断初始化 */
    for (i = 0; i < KEY_NUM; i++) {
        ret = request_irq(dev->irqkey[i].irqnum, dev->irqkey[i].handler,
                IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                dev->irqkey[i].name, &keyinput);
        if (ret < 0) {
            printk("irq %d request failed!\n", dev->irqkey[i].irqnum);
            goto fail_irq;
        }
    }

    /* 初始化定时器 */
    init_timer(&dev->timer);
    dev->timer.function = timer_func;
 
    return 0;

fail_irq:
    for (i = 0; i < KEY_NUM; i++) {
        gpio_free(dev->irqkey[i].gpio);
    }
fail_nd:
    return ret;
}

static int __init keyinput_init(void)
{
    int ret = 0;

    /* 初始化IO */
    ret = keyio_init(&keyinput);
    if (ret != 0) {
        goto fail_keyinit;
    }

    /* 申请 input_dev */
    keyinput.inputdev = input_allocate_device();
    if (keyinput.inputdev == NULL) {
        ret = -EINVAL;
        goto fail_keyinit;
    }

    keyinput.inputdev->name = KEYINPUT_NAME;
    __set_bit(EV_KEY, keyinput.inputdev->evbit);    /* 按键事件 */
    __set_bit(EV_REP, keyinput.inputdev->evbit);    /* 重复事件 */
    __set_bit(KEY_0, keyinput.inputdev->keybit);     /* 按键值 */

    /* 注册 */
    ret = input_register_device(keyinput.inputdev);
    if (ret) {
        goto fail_input_register;
    }

    return 0;

fail_input_register:
    input_free_device(keyinput.inputdev);
fail_keyinit:
    return ret;
}

static void __exit keyinput_exit(void)
{
    int i = 0;

    /* 注销 input_dev */
    input_unregister_device(keyinput.inputdev);

    /* 释放 input_dev */
    input_free_device(keyinput.inputdev);

    /* 释放中断 */
    for (i = 0; i < KEY_NUM; i++) {
        free_irq(keyinput.irqkey[i].irqnum, &keyinput);
    }
    /* 释放IO */
    for (i = 0; i < KEY_NUM; i++) {
        gpio_free(keyinput.irqkey[i].gpio);
    }

    /* 删除定时器 */
    del_timer_sync(&keyinput.timer);
}

/* 模块入口与出口 */
module_init(keyinput_init);
module_exit(keyinput_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("wangpeng");
