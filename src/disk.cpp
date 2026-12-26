#include "disk.h"
#include <limine.h>
#include "ahci.h"
#include "dma.h"
#include "logger.h"
#include "fs.h"
#include "limine.h"
#include "out.h"
#include "tools.h"
static bool test_disk = true;
//static bool format_disk = true; // will only run IF test_disk is true
static volatile limine_hhdm_request hhdm_req = {
    .id = LIMINE_HHDM_REQUEST_ID, .revision = 0 };
static volatile limine_executable_address_request addr_req = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID, .revision = 0 };
uint64_t hhdm_offset, kernel_virt_base, kernel_phys_base;
extern "C" void *memset(void *d, int c, size_t n) {
    auto p = (uint8_t *)d;
    while (n--) *p++ = c;
    return d;
}
extern "C" void *memcpy(void *d, const void *s, size_t n) {
    auto a = (uint8_t *)d;
    auto b = (const uint8_t *)s;
    while (n--) *a++ = *b++;
    return d;
}
struct Save {
    uint32_t magic;
    uint32_t boots;
};
void setup_dma() {
    if (hhdm_req.response && addr_req.response) {
        dma_init(hhdm_req.response->offset,
                 addr_req.response->physical_base,
                 addr_req.response->virtual_base);
    } else {
        qlog("limine: no address info\n");
    }
}
void count_boot() {
    Save s;
    if (!dread(1024 * 1024, &s, sizeof s)) return;
    if (s.magic != 0x45564153) {
        s.magic = 0x45564153;
        s.boots = 0;
    }
    s.boots++;
    if (!dwrite(1024 * 1024, &s, sizeof s)) return;
    flush();
}

void disk_test() {
    hhdm_offset      = hhdm_req.response->offset;
    kernel_virt_base = addr_req.response->virtual_base;
    kernel_phys_base = addr_req.response->physical_base;
    if (test_disk) {
        print("testing disk.", 0x00FFFFFF, 1);
        qlog("running disk test...\n");
        sleep_ms(100);
    }
    uint64_t abar = ahci_find();
    if (!abar) { qlog("no controller\n"); return; }
    if (test_disk) {
        print(".", 0x00FFFFFF, 1);
        if (!ahci_init(abar)) return;
        if (!ahci_init(abar)) { qlog("ahci_init failed\n"); return; }
        if (/*!*/fs_mount()) {
            //if (format_disk) {
            //    print(" [FORMATTING DISK] ", 0x00FFFFFF, 1);
            //    qlog("fmnt\n");
            //    exitable_sleep(2000);
            //    if (!fs_format(64ull * 1024 * 1024)) return; // erases your disk
            //}
        //} else {
            qlog("mntok\n");
        }
        qlog("running file test\n");
        sleep_ms(100);
        print(".", 0x00FFFFFF, 1);

        fs_mkdir("FTST");
        fs_create("FTST/FTST.txt");
        fs_write("FTST/FTST.txt", 0, "hello", 5);

        char buf[64];
        int64_t n = fs_read("FTST/FTST.txt", 0, buf, sizeof buf);

        fs_list("FTST", [](const char *name, uint64_t size, bool is_dir) {
            qlog(name);
            qlog("\n");
        });
        fs_remove("FTST/FTST.txt");
        fs_remove("FTST");
        qlog("disk OK\n");
        println(" OK", 0x00FFFFFF, 1);
        count_boot();
        if (n >= 0) {
            buf[n] = 0;
        }
        sleep_ms(100);
    } else {
        qlog("Test not ran\n");
        count_boot();
    }
}