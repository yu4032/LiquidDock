#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../native/dart_field_offsets.h"

static uint32_t encode_bl(int32_t word_delta)
{
    return 0x94000000u | ((uint32_t)word_delta & 0x03ffffffu);
}

static uint32_t encode_movz_x17(uint16_t imm)
{
    return 0xd2800011u | ((uint32_t)imm << 5);
}

static uint32_t encode_ldr_w_x17(uint32_t rt, uint32_t rn)
{
    return 0xb8716800u | ((rn & 31u) << 5) | (rt & 31u);
}

static uint32_t encode_ldur_w(uint32_t rt, uint32_t rn, uint16_t imm9)
{
    return 0xb8400000u | (((uint32_t)imm9 & 0x1ffu) << 12) | ((rn & 31u) << 5) | (rt & 31u);
}

static uint32_t encode_ldur_x(uint32_t rt, uint32_t rn, uint16_t imm9)
{
    return 0xf8400000u | (((uint32_t)imm9 & 0x1ffu) << 12) | ((rn & 31u) << 5) | (rt & 31u);
}

static uint32_t encode_ldur_d(uint32_t rt, uint32_t rn, uint16_t imm9)
{
    return 0xfc400000u | (((uint32_t)imm9 & 0x1ffu) << 12) | ((rn & 31u) << 5) | (rt & 31u);
}

static uint32_t encode_stur_d(uint32_t rt, uint32_t rn, uint16_t imm9)
{
    return 0xfc000000u | (((uint32_t)imm9 & 0x1ffu) << 12) | ((rn & 31u) << 5) | (rt & 31u);
}

static void test_decode_ws_ctrl_resize_mgr_1383(void)
{
    uint32_t pre[32];
    for (size_t i = 0; i < 32; i++) pre[i] = 0xd503201fu;
    pre[0] = 0xa9bf79fdu;
    pre[9] = encode_movz_x17(0x1ebu);
    pre[10] = encode_ldr_w_x17(0u, 2u);
    pre[13] = encode_ldur_w(4u, 3u, 0x13u);
    pre[22] = encode_bl(32 - 22);
    pre[31] = 0xd65f03c0u;

    size_t off = 0;
    assert(ld_dfo_decode_ws_ctrl_resize_mgr(pre, 32, &off) == 1);
    assert(off == 0x1ebu);
}

static void test_decode_ws_ctrl_resize_mgr_1036(void)
{
    uint32_t pre[32];
    for (size_t i = 0; i < 32; i++) pre[i] = 0xd503201fu;
    pre[0] = 0xa9bf79fdu;
    pre[9] = encode_movz_x17(0x1d7u);
    pre[10] = encode_ldr_w_x17(0u, 2u);
    pre[22] = encode_bl(32 - 22);
    pre[31] = 0xd65f03c0u;

    size_t off = 0;
    assert(ld_dfo_decode_ws_ctrl_resize_mgr(pre, 32, &off) == 1);
    assert(off == 0x1d7u);
}

static void test_decode_ws_ctrl_resize_mgr_fail_closed(void)
{
    uint32_t pre[32];
    for (size_t i = 0; i < 32; i++) pre[i] = 0xd503201fu;
    size_t off = 0xdeadbeefu;
    assert(ld_dfo_decode_ws_ctrl_resize_mgr(pre, 32, &off) == 0);
    assert(off == 0xdeadbeefu);

    pre[5] = encode_movz_x17(0x1d7u);
    pre[6] = encode_ldr_w_x17(0u, 2u);
    pre[12] = 0xd65f03c0u;
    pre[22] = encode_bl(32 - 22);
    assert(ld_dfo_decode_ws_ctrl_resize_mgr(pre, 32, &off) == 0);
}

static void test_decode_rfc_offsets(void)
{
    uint32_t rx_code[16];
    for (size_t i = 0; i < 16; i++) rx_code[i] = 0xd503201fu;
    rx_code[11] = encode_ldur_w(1u, 0u, 0x23u);
    size_t rx_off = 0;
    assert(ld_dfo_decode_rfc_widget_rx(rx_code, 16, &rx_off) == 1);
    assert(rx_off == 0x23u);

    uint32_t cell_code[32];
    for (size_t i = 0; i < 32; i++) cell_code[i] = 0xd503201fu;
    cell_code[4] = encode_ldur_w(1u, 0u, 0x97u);
    cell_code[10] = encode_ldur_w(1u, 0u, 0x9bu);
    cell_code[16] = encode_ldur_w(1u, 0u, 0x9fu);
    cell_code[22] = encode_ldur_w(1u, 0u, 0xa3u);
    size_t offs[4] = {0};
    assert(ld_dfo_decode_rfc_cell_offsets(cell_code, 32, offs) == 1);
    assert(offs[0] == 0x97u && offs[1] == 0x9bu && offs[2] == 0x9fu && offs[3] == 0xa3u);
}

static void test_decode_ext_offsets(void)
{
    /* ComputePipeline.compute */
    uint32_t cp[32];
    for (size_t i = 0; i < 32; i++) cp[i] = 0xd503201fu;
    cp[4] = encode_ldur_w(4u, 0u, 0x23u);
    cp[7] = encode_ldur_w(5u, 0u, 0x27u);
    cp[15] = encode_ldur_d(3u, 3u, 0x33u);
    cp[17] = encode_ldur_w(4u, 3u, 0x3bu);
    size_t orig = 0, ori = 0, lay = 0;
    assert(ld_dfo_decode_compute_pipeline(cp, 32, 0x33u, &orig, &ori, &lay) == 1);
    assert(orig == 0x3bu && ori == 0x23u && lay == 0x27u);

    /* WidgetContainerWidget.widgetContainerHeight */
    uint32_t wch[16];
    for (size_t i = 0; i < 16; i++) wch[i] = 0xd503201fu;
    wch[5] = encode_ldur_w(1u, 0u, 0x6fu);
    wch[7] = encode_ldur_d(0u, 1u, 0x27u);
    size_t gt = 0, th = 0;
    assert(ld_dfo_decode_widget_height_title(wch, 16, &gt, &th) == 1);
    assert(gt == 0x6fu && th == 0x27u);

    /* MiuiWidgetGetxController.initWidgetSize (drifted 0x9b -> 0x9f) */
    uint32_t iws[8];
    for (size_t i = 0; i < 8; i++) iws[i] = 0xd503201fu;
    iws[4] = encode_ldur_w(0u, 4u, 0x9fu);
    size_t wci = 0;
    assert(ld_dfo_decode_widget_ctrl_item(iws, 8, &wci) == 1);
    assert(wci == 0x9fu);

    /* ValidSizeAdaptShortcutMenu.onItemClick */
    uint32_t clk[12];
    for (size_t i = 0; i < 12; i++) clk[i] = 0xd503201fu;
    clk[3] = encode_ldur_w(3u, 1u, 0x23u);
    clk[6] = 0xf85ff060u;
    size_t miw = 0;
    assert(ld_dfo_decode_menu_item_widget(clk, 12, &miw) == 1);
    assert(miw == 0x23u);

    /* RxImpl.value */
    uint32_t rx[12];
    for (size_t i = 0; i < 12; i++) rx[i] = 0xd503201fu;
    rx[8] = encode_ldur_w(0u, 1u, 0x13u);
    size_t rxv = 0;
    assert(ld_dfo_decode_rx_value(rx, 12, &rxv) == 1);
    assert(rxv == 0x13u);

    /* ItemInfoModel.copy */
    uint32_t ic[24];
    for (size_t i = 0; i < 24; i++) ic[i] = 0xd503201fu;
    static const uint16_t raw[12] = { 0x07, 0x0f, 0x17, 0x1f, 0x27, 0x2f, 0x37, 0x3f, 0x47, 0x4f, 0x57, 0x6b };
    for (size_t i = 0; i < 12; i++) ic[i + 2] = encode_ldur_x((uint32_t)(i + 2), 1u, raw[i]);
    size_t io[11] = {0};
    assert(ld_dfo_decode_item_info_copy(ic, 24, io) == 1);
    assert(io[0] == 0x07u && io[1] == 0x0fu && io[2] == 0x1fu && io[3] == 0x27u &&
           io[4] == 0x2fu && io[5] == 0x37u && io[6] == 0x3fu && io[7] == 0x47u &&
           io[8] == 0x4fu && io[9] == 0x57u && io[10] == 0x6bu);

    /* FolderLayout1x1.calItemSize */
    uint32_t fl1[20];
    for (size_t i = 0; i < 20; i++) fl1[i] = 0xd503201fu;
    fl1[3] = encode_ldur_w(0u, 1u, 0x43u);
    fl1[8] = encode_stur_d(1u, 1u, 0x0fu);
    fl1[9] = encode_stur_d(1u, 1u, 0x17u);
    fl1[10] = encode_stur_d(0u, 1u, 0x27u);
    fl1[11] = encode_stur_d(0u, 1u, 0x1fu);
    size_t hot = 0, pw = 0, ph = 0;
    assert(ld_dfo_decode_fls_1x1(fl1, 20, &hot, &pw, &ph) == 1);
    assert(hot == 0x43u && pw == 0x27u && ph == 0x1fu);

    /* FolderClingBlurController.inLaptopAllApps */
    uint32_t fb[8];
    for (size_t i = 0; i < 8; i++) fb[i] = 0xd503201fu;
    fb[2] = encode_ldur_w(0u, 1u, 0x2fu);
    size_t lap = 0;
    assert(ld_dfo_decode_folder_blur_laptop(fb, 8, &lap) == 1);
    assert(lap == 0x2fu);
}

int main(void)
{
    test_decode_ws_ctrl_resize_mgr_1383();
    test_decode_ws_ctrl_resize_mgr_1036();
    test_decode_ws_ctrl_resize_mgr_fail_closed();
    test_decode_rfc_offsets();
    test_decode_ext_offsets();
    printf("widget_resize_offsets_test: PASS\n");
    return 0;
}
