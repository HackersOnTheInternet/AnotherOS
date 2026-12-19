// Framebuffer time!!!
#include "limine.h"
#include "display.h"
#include "font.h"
// Yayy
static volatile uint64_t base_rev[] = LIMINE_BASE_REVISION(0);
static volatile struct limine_framebuffer_request fbr = {
	.id = LIMINE_FRAMEBUFFER_REQUEST_ID,
	.revision = 0,
	.response = nullptr
};
bool display_ready() {
	return LIMINE_BASE_REVISION_SUPPORTED(base_rev)
		&& fbr.response != nullptr
		&& fbr.response->framebuffer_count > 0;
}
// PLOT
void plot_pixel(uint64_t x, uint64_t y, uint32_t col) {
    if (fbr.response == nullptr || fbr.response->framebuffer_count == 0) { return; }
    auto *fb = fbr.response->framebuffers[0];
    if (x >= fb->width || y >= fb->height) return;
    auto *row = reinterpret_cast<volatile uint32_t *>(reinterpret_cast<volatile uint8_t *>(fb->address) + y * fb->pitch);
    row[x] = col;
}
uint64_t get_height() {
	if (fbr.response == nullptr || fbr.response->framebuffer_count == 0) { return -1; }
	auto *fb = fbr.response->framebuffers[0];
	return fb->height;
}
uint64_t get_width() {
	if (fbr.response == nullptr || fbr.response->framebuffer_count == 0) { return -1; }
	auto *fb = fbr.response->framebuffers[0];
	return fb->width;
}
// DRAW LOOP
void write_char(uint64_t x, uint64_t y, const uint8_t character[8], uint32_t color, uint64_t scale) {
	for (uint64_t row = 0; row < 8; ++row) {
		uint8_t row_bits = character[row];
		for (uint64_t col = 0; col < 8; ++col) {
			bool on = (row_bits >> col) & 1;
			uint32_t c = on ? color : 0x00000000;
				for (uint64_t dy = 0; dy < scale; ++dy) {
					for (uint64_t dx = 0; dx < scale; ++dx) {
						plot_pixel(x + col * scale + dx, y + row * scale + dy, c);
					}
				}
			}
		}
	}
// Write :)
void write(uint64_t x, uint64_t	y, const char *s, uint32_t color, uint64_t scale) {
	uint64_t bx = x;
	//uint64_t by = y; //unused variable

	for (; *s; ++s, x += 8 * scale) {
		if (s[0] == '\n' && s[1] == '\0') { y += 10 * scale; x = bx; }
		write_char(x, y, get_glyph(*s), color, scale);
	}
}
// Clear
void clear(uint64_t color) {
	if (fbr.response == nullptr || fbr.response->framebuffer_count == 0) { return; }
	auto *fb = fbr.response->framebuffers[0];
	uint64_t *p = (uint64_t *)fb->address;
	uint64_t count = (fb->pitch / 4) * fb->height;
	for (uint64_t i = 0; i < count; i++) {
		p[i] = color;
	}

}