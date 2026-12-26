// hal/gfx.h on the Amiga: graphics.library and diskfont.library

#include "hal/gfx.h"
#include "hal/system.h"

#include "core/amos.h"
#include "core/amiga.h"

#define GRAPHICS_BASE_NAME (amos::ptr<struct GfxBase>(amos::wdata().GfxBase))
#include <proto/graphics.h>
#include <graphics/gfxbase.h>
#define DISKFONT_BASE_NAME (amos::ptr<struct Library>(amos::wdata().FntBase))
#include <proto/diskfont.h>
#define LAYERS_BASE_NAME (amos::ptr<struct Library>(amos::wdata().LayBase))
#include <proto/layers.h>

namespace amos::hal {

void set_a_pen(RastPort *rp, uint32_t pen) { SetAPen(rp, pen); }
void set_b_pen(RastPort *rp, uint32_t pen) { SetBPen(rp, pen); }
void set_draw_mode(RastPort *rp, uint32_t mode) { SetDrMd(rp, mode); }

void move(RastPort *rp, int32_t x, int32_t y) { Move(rp, x, y); }
void draw(RastPort *rp, int32_t x, int32_t y) { Draw(rp, x, y); }
void poly_draw(RastPort *rp, int32_t count, const int16_t *points) { PolyDraw(rp, count, const_cast<int16_t *>(points)); }
void draw_ellipse(RastPort *rp, int32_t x, int32_t y, int32_t rx, int32_t ry) { DrawEllipse(rp, x, y, rx, ry); }
void rect_fill(RastPort *rp, int32_t x1, int32_t y1, int32_t x2, int32_t y2) { RectFill(rp, x1, y1, x2, y2); }
void write_pixel(RastPort *rp, int32_t x, int32_t y) { WritePixel(rp, x, y); }
int32_t read_pixel(RastPort *rp, int32_t x, int32_t y) { return ReadPixel(rp, x, y); }

void init_area(AreaInfo *area, void *buffer, int32_t vertices) { InitArea(area, buffer, vertices); }
void area_move(RastPort *rp, int32_t x, int32_t y) { AreaMove(rp, x, y); }
void area_draw(RastPort *rp, int32_t x, int32_t y) { AreaDraw(rp, x, y); }
void area_end(RastPort *rp) { AreaEnd(rp); }
bool fill_ellipse(RastPort *rp, int32_t x, int32_t y, int32_t rx, int32_t ry)
{
    struct AreaInfo area = {}, *area_was = rp->AreaInfo;
    struct TmpRas raster, *raster_was = rp->TmpRas;
    UWORD vertices[5 * 5] = {};
    uint32_t size = uint32_t(rp->BitMap->BytesPerRow) * rp->BitMap->Rows;
    void *memory = raster_was ? nullptr : allocate(size, MEMF_CHIP);
    if (!raster_was && !memory)
        return false;
    if (!area_was) {
        InitArea(&area, vertices, 5);
        rp->AreaInfo = &area;
    }
    if (memory)
        rp->TmpRas = InitTmpRas(&raster, static_cast<BYTE *>(memory), size);
    bool done = !AreaEllipse(rp, x, y, rx, ry) && !AreaEnd(rp);
    rp->AreaInfo = area_was;
    rp->TmpRas = raster_was;
    if (memory)
        release(memory, size);
    return done;
}
void init_tmp_ras(TmpRas *t, void *buffer, int32_t length) { InitTmpRas(t, static_cast<BYTE *>(buffer), length); }

void text(RastPort *rp, const char *s, uint32_t length) { Text(rp, s, length); }
uint32_t text_length(RastPort *rp, const char *s, uint32_t length) { return TextLength(rp, s, length); }
void set_font(RastPort *rp, TextFont *font) { SetFont(rp, font); }
TextFont *open_font(TextAttr *attr, bool disk) { return disk ? OpenDiskFont(attr) : OpenFont(attr); }
void close_font(TextFont *font) { CloseFont(font); }
TextFont *bank_font(uint8_t *bank)
{
    TextFont *f = reinterpret_cast<TextFont *>(bank + 24);
    auto part = [bank](int at) { return amos::peek_l(bank + at) ? bank + amos::peek_l(bank + at) : nullptr; };
    f->tf_Flags = UBYTE((f->tf_Flags & ~FPF_DISKFONT & ~0x80) | FPF_ROMFONT);
    f->tf_Message.mn_Node.ln_Succ = f->tf_Message.mn_Node.ln_Pred = nullptr;
    f->tf_Message.mn_ReplyPort = nullptr;
    f->tf_Message.mn_Node.ln_Name = reinterpret_cast<char *>(bank + 76);
    f->tf_CharData = part(8);
    f->tf_CharLoc = part(12);
    f->tf_CharSpace = part(16);
    f->tf_CharKern = part(20);
    return f;
}

void init_bitmap(BitMap *bm, int32_t planes, int32_t width, int32_t height) { InitBitMap(bm, planes, width, height); }
int32_t blit_bitmap(BitMap *from, int32_t x1, int32_t y1, BitMap *to, int32_t x2, int32_t y2, int32_t width,
                    int32_t height, uint32_t minterm, uint32_t mask, void *buffer)
{
    return BltBitMap(from, x1, y1, to, x2, y2, width, height, minterm, mask, static_cast<PLANEPTR>(buffer));
}
void blit_masked(BitMap *from, int32_t x1, int32_t y1, RastPort *to, int32_t x2, int32_t y2, int32_t width,
                 int32_t height, uint32_t minterm, void *mask)
{
    BltMaskBitMapRastPort(from, x1, y1, to, x2, y2, width, height, minterm, static_cast<PLANEPTR>(mask));
}
ColorMap *get_color_map(int32_t entries) { return GetColorMap(entries); }
void free_color_map(ColorMap *map) { FreeColorMap(map); }
void set_rgb4_cm(ColorMap *map, int32_t n, uint32_t r, uint32_t g, uint32_t b) { SetRGB4CM(map, n, r, g, b); }

Region *new_region() { return NewRegion(); }
bool or_rect_region(Region *region, Rectangle *rect) { return OrRectRegion(region, rect); }
void dispose_region(Region *region) { DisposeRegion(region); }

Layer_Info *new_layer_info() { return NewLayerInfo(); }
void dispose_layer_info(Layer_Info *info) { DisposeLayerInfo(info); }
Layer *create_upfront_layer(Layer_Info *info, BitMap *bm, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                            uint32_t flags, BitMap *super)
{
    return CreateUpfrontLayer(info, bm, x0, y0, x1, y1, flags, super);
}
void delete_layer(Layer *layer) { DeleteLayer(0, layer); }
Region *install_clip_region(Layer *layer, Region *region) { return InstallClipRegion(layer, region); }

int32_t avail_fonts(char *buffer, int32_t size, uint32_t types) { return AvailFonts(buffer, size, types); }

void own_blitter() { OwnBlitter(); }
void disown_blitter() { DisownBlitter(); }
void wait_blit() { WaitBlit(); }
void wait_frame() { WaitTOF(); }
void load_view(View *view) { LoadView(view); }

void gfx_call(int16_t lvo, AllRegs &r) { amos_call_all(&r, ptr<uint8_t>(wdata().GfxBase) + lvo); }

uint32_t system_copper() { return address(GRAPHICS_BASE_NAME->copinit); }
uint16_t system_bplcon0() { return GRAPHICS_BASE_NAME->system_bplcon0; }

} // namespace amos::hal
