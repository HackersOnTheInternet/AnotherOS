#include "e1000.h"
#include "pci.h"
#include "dma.h"
#include "alloc.h"
#include "logger.h"
#include "tools.h"
namespace {
struct PciDevice { uint8_t bus, dev, func; };
bool pci_find(uint16_t vendor, uint16_t device, PciDevice *out) {
    for (uint32_t bus = 0; bus < 256; bus++) {
        for (uint32_t dev = 0; dev < 32; dev++) {
            if ((pci_read(bus, dev, 0, 0x00) & 0xFFFF) == 0xFFFF) continue;
            uint32_t header = (pci_read(bus, dev, 0, 0x0C) >> 16) & 0xFF;
            uint32_t nfuncs = (header & 0x80) ? 8 : 1;
            for (uint32_t f = 0; f < nfuncs; f++) {
                uint32_t id = pci_read(bus, dev, f, 0x00);
                if ((id & 0xFFFF) == 0xFFFF) continue;
                if ((id & 0xFFFF) == vendor && (id >> 16) == device) {
                    out->bus = bus; out->dev = dev; out->func = f;
                    return true;
                }
            }
        }
    }
    return false;
}
void pci_enable_bus_master(const PciDevice &d) {
    uint32_t cmd = pci_read(d.bus, d.dev, d.func, 0x04) & 0xFFFF;
    cmd |= (1 << 1) | (1 << 2);
    pci_write(d.bus, d.dev, d.func, 0x04, cmd);
}
constexpr uint16_t VENDOR_INTEL = 0x8086;
constexpr uint16_t DEVICE_IDS[] = { 0x100E, 0x100F, 0x1004 };
constexpr uint32_t REG_CTRL   = 0x0000;
constexpr uint32_t REG_STATUS = 0x0008;
constexpr uint32_t REG_EERD   = 0x0014;
constexpr uint32_t REG_ICR    = 0x00C0;
constexpr uint32_t REG_IMC    = 0x00D8;
constexpr uint32_t REG_RCTL   = 0x0100;
constexpr uint32_t REG_TCTL   = 0x0400;
constexpr uint32_t REG_TIPG   = 0x0410;
constexpr uint32_t REG_RDBAL  = 0x2800;
constexpr uint32_t REG_RDBAH  = 0x2804;
constexpr uint32_t REG_RDLEN  = 0x2808;
constexpr uint32_t REG_RDH    = 0x2810;
constexpr uint32_t REG_RDT    = 0x2818;
constexpr uint32_t REG_TDBAL  = 0x3800;
constexpr uint32_t REG_TDBAH  = 0x3804;
constexpr uint32_t REG_TDLEN  = 0x3808;
constexpr uint32_t REG_TDH    = 0x3810;
constexpr uint32_t REG_TDT    = 0x3818;
constexpr uint32_t REG_MTA    = 0x5200;
constexpr uint32_t REG_RAL0   = 0x5400;
constexpr uint32_t REG_RAH0   = 0x5404;
constexpr uint32_t CTRL_LRST    = 1u << 3;
constexpr uint32_t CTRL_ASDE    = 1u << 5;
constexpr uint32_t CTRL_SLU     = 1u << 6;
constexpr uint32_t CTRL_RST     = 1u << 26;
constexpr uint32_t CTRL_PHY_RST = 1u << 31;
constexpr uint32_t STATUS_LU    = 1u << 1;
constexpr uint32_t RCTL_EN    = 1u << 1;
constexpr uint32_t RCTL_BAM   = 1u << 15;
constexpr uint32_t RCTL_SECRC = 1u << 26;
constexpr uint32_t TCTL_EN    = 1u << 1;
constexpr uint32_t TCTL_PSP   = 1u << 3;
constexpr uint32_t RAH_AV     = 1u << 31;
constexpr uint8_t RX_DD  = 1 << 0;
constexpr uint8_t RX_EOP = 1 << 1;
constexpr uint8_t TX_DD  = 1 << 0;
constexpr uint8_t TX_CMD_EOP  = 1 << 0;
constexpr uint8_t TX_CMD_IFCS = 1 << 1;
constexpr uint8_t TX_CMD_RS   = 1 << 3;
constexpr uint32_t RX_COUNT = 32;
constexpr uint32_t TX_COUNT = 32;
constexpr size_t   BUF_SIZE = 2048;
constexpr size_t   MAX_FRAME = 1518;
struct __attribute__((packed)) RxDesc {
    uint64_t addr;
    uint16_t length;
    uint16_t checksum;
    uint8_t  status;
    uint8_t  errors;
    uint16_t special;
};
struct __attribute__((packed)) TxDesc {
    uint64_t addr;
    uint16_t length;
    uint8_t  cso;
    uint8_t  cmd;
    uint8_t  status;
    uint8_t  css;
    uint16_t special;
};
static_assert(sizeof(RxDesc) == 16, "RxDesc must be 16 bytes");
static_assert(sizeof(TxDesc) == 16, "TxDesc must be 16 bytes");
volatile uint8_t *mmio = nullptr;
volatile RxDesc  *rx_ring = nullptr;
volatile TxDesc  *tx_ring = nullptr;
uint8_t *rx_bufs = nullptr;
uint8_t *tx_bufs = nullptr;
void *raw_rx_ring = nullptr, *raw_tx_ring = nullptr, *raw_rx_bufs = nullptr, *raw_tx_bufs = nullptr;
uint32_t rx_cur = 0, tx_tail = 0;
uint8_t mac_addr[6] = {};
bool ready = false;
inline uint32_t rd(uint32_t reg) { return *reinterpret_cast<volatile uint32_t *>(mmio + reg); }
inline void wr(uint32_t reg, uint32_t v) { *reinterpret_cast<volatile uint32_t *>(mmio + reg) = v; }
inline void barrier() { asm volatile ("mfence" ::: "memory"); }
void *alloc_aligned(size_t size, size_t align, void **raw_out) {
    void *raw = kcalloc(1, size + align);
    if (!raw) return nullptr;
    uintptr_t a = (reinterpret_cast<uintptr_t>(raw) + align - 1) & ~(uintptr_t)(align - 1);
    *raw_out = raw;
    return reinterpret_cast<void *>(a);
}
void free_all() {
    kree(raw_rx_ring); kree(raw_tx_ring); kree(raw_rx_bufs); kree(raw_tx_bufs);
    raw_rx_ring = raw_tx_ring = raw_rx_bufs = raw_tx_bufs = nullptr;
    rx_ring = nullptr; tx_ring = nullptr; rx_bufs = tx_bufs = nullptr;
}
bool eeprom_read(uint8_t addr, uint16_t *out) {
    wr(REG_EERD, 1u | (uint32_t(addr) << 8));
    for (int i = 0; i < 100000; i++) {
        uint32_t v = rd(REG_EERD);
        if (v & (1u << 4)) { *out = v >> 16; return true; }
    }
    return false;
}
}
void format_mac(const uint8_t mac[6], char out[18]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 6; i++) {
        out[i * 3]     = hex[mac[i] >> 4];
        out[i * 3 + 1] = hex[mac[i] & 0xF];
        out[i * 3 + 2] = (i < 5) ? ':' : '\0';
    }
}
bool e1000_init() {
    if (ready) return true;
    PciDevice dev;
    bool found = false;
    for (uint16_t id : DEVICE_IDS) {
        if (pci_find(VENDOR_INTEL, id, &dev)) { found = true; break; }
    }
    if (!found) { qlog("e1000: no device found\n"); return false; }
    pci_enable_bus_master(dev);
    uint32_t bar0 = pci_read(dev.bus, dev.dev, dev.func, 0x10);
    if (bar0 & 1) { qlog("e1000: BAR0 is I/O space, expected MMIO\n"); return false; }
    uint64_t phys = bar0 & ~0xFu;
    if (((bar0 >> 1) & 3) == 2)
        phys |= uint64_t(pci_read(dev.bus, dev.dev, dev.func, 0x14)) << 32;
    mmio = static_cast<volatile uint8_t *>(dma_to_virt(phys));
    wr(REG_IMC, 0xFFFFFFFF);
    wr(REG_RCTL, 0);
    wr(REG_TCTL, TCTL_PSP);
    wr(REG_CTRL, rd(REG_CTRL) | CTRL_RST);
    for (int i = 0; i < 1000000 && (rd(REG_CTRL) & CTRL_RST); i++) {}
    wr(REG_IMC, 0xFFFFFFFF);
    (void)rd(REG_ICR);
    wr(REG_CTRL, (rd(REG_CTRL) | CTRL_SLU | CTRL_ASDE) & ~(CTRL_LRST | CTRL_PHY_RST));
    uint32_t ral = rd(REG_RAL0), rah = rd(REG_RAH0) & 0xFFFF;
    if (ral == 0 && rah == 0) {
        uint16_t w[3];
        for (uint8_t i = 0; i < 3; i++) {
            if (!eeprom_read(i, &w[i])) { qlog("e1000: can't read MAC\n"); return false; }
        }
        ral = w[0] | (uint32_t(w[1]) << 16);
        rah = w[2];
    }
    mac_addr[0] = ral & 0xFF;         mac_addr[1] = (ral >> 8) & 0xFF;
    mac_addr[2] = (ral >> 16) & 0xFF; mac_addr[3] = (ral >> 24) & 0xFF;
    mac_addr[4] = rah & 0xFF;         mac_addr[5] = (rah >> 8) & 0xFF;
    wr(REG_RAL0, ral);
    wr(REG_RAH0, rah | RAH_AV);
    for (uint32_t i = 0; i < 128; i++) wr(REG_MTA + i * 4, 0);
    rx_ring = static_cast<volatile RxDesc *>(alloc_aligned(RX_COUNT * sizeof(RxDesc), 4096, &raw_rx_ring));
    tx_ring = static_cast<volatile TxDesc *>(alloc_aligned(TX_COUNT * sizeof(TxDesc), 4096, &raw_tx_ring));
    rx_bufs = static_cast<uint8_t *>(alloc_aligned(RX_COUNT * BUF_SIZE, BUF_SIZE, &raw_rx_bufs));
    tx_bufs = static_cast<uint8_t *>(alloc_aligned(TX_COUNT * BUF_SIZE, BUF_SIZE, &raw_tx_bufs));
    if (!rx_ring || !tx_ring || !rx_bufs || !tx_bufs) {
        qlog("e1000: out of memory\n");
        free_all();
        return false;
    }
    auto show = [](const char *label, uint64_t v) {
        qlog(label);
        char *s = itoa(int64_t(v), 16);
        if (s) { qlog(s); kree(s); }
        qlog("\n");
    };
    qlog(dma_ready() ? "dma_init: called\n" : "dma_init: NOT called\n");
    show("hhdm     ", reinterpret_cast<uint64_t>(dma_to_virt(0)));
    show("ring virt ", reinterpret_cast<uint64_t>(rx_ring));
    show("ring phys ", dma_to_phys(const_cast<RxDesc *>(rx_ring)));
    for (uint32_t i = 0; i < RX_COUNT; i++) {
        rx_ring[i].addr = dma_to_phys(rx_bufs + i * BUF_SIZE);
        rx_ring[i].status = 0;
    }
    for (uint32_t i = 0; i < TX_COUNT; i++) {
        tx_ring[i].addr = dma_to_phys(tx_bufs + i * BUF_SIZE);
        tx_ring[i].cmd = 0;
        tx_ring[i].status = TX_DD;
    }
    barrier();
    uint64_t rp = dma_to_phys(const_cast<RxDesc *>(rx_ring));
    wr(REG_RDBAL, uint32_t(rp));
    wr(REG_RDBAH, uint32_t(rp >> 32));
    wr(REG_RDLEN, RX_COUNT * sizeof(RxDesc));
    wr(REG_RDH, 0);
    wr(REG_RDT, RX_COUNT - 1);
    rx_cur = 0;
    uint64_t tp = dma_to_phys(const_cast<TxDesc *>(tx_ring));
    wr(REG_TDBAL, uint32_t(tp));
    wr(REG_TDBAH, uint32_t(tp >> 32));
    wr(REG_TDLEN, TX_COUNT * sizeof(TxDesc));
    wr(REG_TDH, 0);
    wr(REG_TDT, 0);
    tx_tail = 0;
    wr(REG_TIPG, 10 | (8u << 10) | (6u << 20));
    wr(REG_TCTL, TCTL_EN | TCTL_PSP | (0x10u << 4) | (0x40u << 12));
    wr(REG_RCTL, RCTL_EN | RCTL_BAM | RCTL_SECRC);
    ready = true;
    qlog("e1000: initialised\n");
    return true;
}
bool e1000_link_up() {
    return ready && (rd(REG_STATUS) & STATUS_LU);
}
void e1000_get_mac(uint8_t out[6]) {
    for (int i = 0; i < 6; i++) out[i] = mac_addr[i];
}
bool e1000_send(const void *frame, size_t len) {
    if (!ready || !frame || len == 0 || len > MAX_FRAME) return false;
    volatile TxDesc *d = &tx_ring[tx_tail];
    if (!(d->status & TX_DD)) return false;
    uint8_t *dst = tx_bufs + size_t(tx_tail) * BUF_SIZE;
    const uint8_t *src = static_cast<const uint8_t *>(frame);
    for (size_t i = 0; i < len; i++) dst[i] = src[i];
    d->length = uint16_t(len);
    d->cmd = TX_CMD_EOP | TX_CMD_IFCS | TX_CMD_RS;
    d->status = 0;
    uint32_t next = (tx_tail + 1) % TX_COUNT;
    barrier();
    wr(REG_TDT, next);
    tx_tail = next;
    for (int i = 0; i < 1000000 && !(d->status & TX_DD); i++) {}
    if (d->status & TX_DD)        qlog("tx: done\n");
    else if (rd(REG_TDH) == next) qlog("tx: bad descriptor\n");
    else                          qlog("tx: card not responding\n");
    return true;
}
int e1000_receive(void *buf, size_t buf_size) {
    if (!ready) return -1;
    for (;;) {
        volatile RxDesc *d = &rx_ring[rx_cur];
        uint8_t status = d->status;
        if (!(status & RX_DD)) return 0;
        barrier();
        size_t len = d->length;
        bool good = (status & RX_EOP) && d->errors == 0 && len > 0;
        int result = 0;
        if (good && buf) {
            if (len > buf_size) len = buf_size;
            const uint8_t *src = rx_bufs + size_t(rx_cur) * BUF_SIZE;
            uint8_t *dst = static_cast<uint8_t *>(buf);
            for (size_t i = 0; i < len; i++) dst[i] = src[i];
            result = int(len);
        }
        d->status = 0;
        uint32_t freed = rx_cur;
        rx_cur = (rx_cur + 1) % RX_COUNT;
        barrier();
        wr(REG_RDT, freed);
        if (result > 0) return result;
    }
}