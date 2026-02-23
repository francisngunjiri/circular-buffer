#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/device.h>

#define DEVICE_NAME "secret_buffer"
#define CLASS_NAME  "secret_class"
#define BUFFER_SIZE 1024

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Francis");

static int major_number;
static char buffer[BUFFER_SIZE];
static int head = 0;
static int tail = 0;
static struct mutex buffer_lock;
static struct class* char_class  = NULL;
static struct device* char_device = NULL;

static char *secret_devnode(const struct device *dev, umode_t *mode) {
    if (mode) *mode = 0666;
    return NULL;
}

static ssize_t dev_read(struct file *file, char __user *user_buffer, size_t len, loff_t *offset) {
    size_t bytes_read = 0;
    mutex_lock(&buffer_lock);
    while (bytes_read < len && head != tail) {
        if (copy_to_user(user_buffer + bytes_read, &buffer[tail], 1)) {
            mutex_unlock(&buffer_lock);
            return -EFAULT;
        }
        tail = (tail + 1) % BUFFER_SIZE;
        bytes_read++;
    }
    mutex_unlock(&buffer_lock);
    return bytes_read;
}

static ssize_t dev_write(struct file *file, const char __user *user_buffer, size_t len, loff_t *offset) {
    size_t bytes_written = 0;
    mutex_lock(&buffer_lock);
    while (bytes_written < len && ((head + 1) % BUFFER_SIZE) != tail) {
        if (copy_from_user(&buffer[head], user_buffer + bytes_written, 1)) {
            mutex_unlock(&buffer_lock);
            return -EFAULT;
        }
        head = (head + 1) % BUFFER_SIZE;
        bytes_written++;
    }
    mutex_unlock(&buffer_lock);
    return bytes_written;
}

static int dev_open(struct inode *inodep, struct file *filep) { return 0; }
static int dev_release(struct inode *inodep, struct file *filep) { return 0; }

static struct file_operations fops = {
    .open = dev_open,
    .release = dev_release,
    .read = dev_read,
    .write = dev_write,
};

static int __init secret_init(void) {
    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) return major_number;

    char_class = class_create(CLASS_NAME);
    if (IS_ERR(char_class)) {
        unregister_chrdev(major_number, DEVICE_NAME);
        return PTR_ERR(char_class);
    }
    char_class->devnode = secret_devnode;

    char_device = device_create(char_class, NULL, MKDEV(major_number, 0), NULL, DEVICE_NAME);
    mutex_init(&buffer_lock);
    return 0;
}

static void __exit secret_exit(void) {
    device_destroy(char_class, MKDEV(major_number, 0));
    class_destroy(char_class);
    unregister_chrdev(major_number, DEVICE_NAME);
    mutex_destroy(&buffer_lock);
}

module_init(secret_init);
module_exit(secret_exit);