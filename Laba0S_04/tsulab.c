#include <linux/module.h>      
#include <linux/kernel.h>      
#include <linux/printk.h>      
#include <linux/proc_fs.h>     
#include <linux/uaccess.h>     
#include <linux/jiffies.h>    
#include <linux/version.h>     
#include <linux/workqueue.h>   
#include <linux/random.h>   
#include <linux/delay.h> 

MODULE_LICENSE("GPL");
MODULE_AUTHOR("TSU Student");
MODULE_DESCRIPTION("TSU Lab 4: workqueue module with random tasks");

#define MAX_CONCURRENT_WORKS 4
#define NUM_WORKS 5

static bool module_unloading = false;
static struct workqueue_struct *tsu_wq;
static struct proc_dir_entry *proc_file;

struct tsu_work {
    struct work_struct work;   
    unsigned int id;           
    unsigned int stages;       
    unsigned int completed;    
};
static struct tsu_work works[NUM_WORKS];

static void tsu_work_handler(struct work_struct *work) {
    struct tsu_work *item;
    unsigned int stage;

    item = container_of(work, struct tsu_work, work);
    
    pr_info("Work %u started (total stages: %u)\n", item->id, item->stages);

    for (stage = 0; stage < item->stages; ++stage) {
        if (module_unloading) {
            pr_info("Work %u CANCELLED at stage %u/%u\n", 
                    item->id, stage + 1, item->stages);
            return; 
        }

        pr_info("Work %u: stage %u/%u\n", item->id, stage + 1, item->stages);
        
        msleep(1000); 
        
        item->completed = stage + 1;
    }
    
    pr_info("Work %u finished successfully\n", item->id);
}
static ssize_t procfile_read(struct file *file, char __user *buffer,
                             size_t buffer_length, loff_t *offset) {
    char message[128];
    size_t length;
    unsigned long uptime_seconds = jiffies / HZ;

    if (*offset != 0)
        return 0;

    length = snprintf(message, sizeof(message), "System uptime: %lu seconds\n", uptime_seconds);
    if (length > buffer_length)
        length = buffer_length;

    if (copy_to_user(buffer, message, length))
        return -EFAULT;

    *offset += length;
    return length;
}
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_file_ops = {
    .proc_read = procfile_read,
};
#else
static const struct file_operations proc_file_ops = {
    .read = procfile_read,
};
#endif
static int __init tsulab_init(void) {
    int i;
    unsigned int random_stages;
    proc_file = proc_create("tsulab", 0644, NULL, &proc_file_ops);
    if (!proc_file) {
        pr_err("Failed to create /proc/tsulab\n");
        return -ENOMEM;
    }
    tsu_wq = alloc_workqueue("tsu_lab_wq", WQ_UNBOUND, MAX_CONCURRENT_WORKS);
    if (!tsu_wq) {
        pr_err("Failed to allocate workqueue\n");
        proc_remove(proc_file);
        return -ENOMEM;
    }
    for (i = 0; i < NUM_WORKS; ++i) {
        works[i].id = i + 1;
        works[i].completed = 0;
        
        random_stages = (get_random_u32() % 5) + 2; 
        works[i].stages = random_stages;

        INIT_WORK(&works[i].work, tsu_work_handler);
        queue_work(tsu_wq, &works[i].work);
    }

    pr_info("TSU Lab 4: Module loaded. %d works queued with random parameters.\n", NUM_WORKS);
    return 0;
}
static void __exit tsulab_exit(void) {
    int i;
    module_unloading = true;
    flush_workqueue(tsu_wq);
    for (i = 0; i < NUM_WORKS; ++i) {
        if (works[i].completed < works[i].stages) {
            pr_info("Work %u was CANCELLED. Completed %u/%u stages.\n",
                    works[i].id, works[i].completed, works[i].stages);
        } else {
            pr_info("Work %u was PROCESSED. Completed %u/%u stages.\n",
                    works[i].id, works[i].completed, works[i].stages);
        }
    }
    destroy_workqueue(tsu_wq);
    proc_remove(proc_file);

    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);