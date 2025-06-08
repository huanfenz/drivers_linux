KERNELDIR := /workdir/linux/IMX6ULL/linux/linux-imx-nxp
CURRENT_PATH := $(shell pwd) 
obj-m := imx6uirq.o tasklet.o work.o

build: kernel_modules 

kernel_modules:
	$(MAKE) -C $(KERNELDIR) M=$(CURRENT_PATH) modules 
clean: 
	$(MAKE) -C $(KERNELDIR) M=$(CURRENT_PATH) clean