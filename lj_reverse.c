/*
 * Clean-room source reconstruction of HP's prnt/plugins/lj-x86_64.so
 * (hplip-plugin 3.26.10) from the original HP binary, verified by
 * differential testing against the shipped shared object.
 *
 * Exported ABI:
 *   hp_init_lib
 *   hpOutputBie
 *   hp_encode_bits_to_jbig
 *   write_comp_byte
 *   HPJetReadyCompress
 *
 * The JBIG encoder itself is JBIG-KIT (libjbig), as in the HP plugin.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <jbig.h>

#include "hpjbig_wrapper.h"

int hp_init_lib(int iFlags)
{
    (void)iFlags;
    const char *uri = getenv("DEVICE_URI");
    if (uri && strncmp(uri, "hp:", 3) == 0)
        return 1;

    fwrite("Error: This module is designed to work with HP Printers only\n",
           1, 0x3d, stderr);
    return 0;
}

void hpOutputBie(unsigned char *start, size_t len, void *output)
{
    HPLJZjcBuff *outbuf = (HPLJZjcBuff *)output;
    memcpy(&outbuf->pszCompressedData[outbuf->dwTotalSize], start, len);
    outbuf->dwTotalSize += len;
}

int hp_encode_bits_to_jbig(int iWidth, int iHeight, unsigned char **pBuff,
                           HPLJZjcBuff *pOutBuff,
                           HPLJZjsJbgEncSt *pJbgEncSt)
{
    struct jbg_enc_state s;

    jbg_enc_init(&s, iWidth, iHeight, 1, pBuff, hpOutputBie, pOutBuff);
    jbg_enc_options(&s, JBG_SMID | JBG_ILEAVE,
                    JBG_LRLTWO | JBG_TPDON | JBG_TPBON | JBG_DPON,
                    0x80, 0, 0);
    jbg_enc_out(&s);
    jbg_enc_free(&s);

    pJbgEncSt->d = s.d;
    pJbgEncSt->xd = s.xd;
    pJbgEncSt->yd = s.yd;
    pJbgEncSt->dl = s.dl;
    pJbgEncSt->l0 = s.l0;
    pJbgEncSt->order = s.order;
    pJbgEncSt->planes = s.planes;
    pJbgEncSt->options = s.options;
    pJbgEncSt->mx = s.mx;
    pJbgEncSt->my = s.my;

    return 0;
}

uint8_t *write_comp_byte(uint8_t val, uint8_t *outptr, uint8_t *pastoutmem)
{
    if (outptr >= pastoutmem)
        return NULL;
    *outptr++ = val;
    return outptr;
}

static uint8_t *encode_count2(int count, int over, uint8_t *outptr,
                              uint8_t *pastoutmem)
{
    (void)pastoutmem;
    if (count >= over) {
        count -= over;
        while (count > 0xFE) {
            count -= 0xFF;
            *outptr++ = 0xFF;
        }
        *outptr++ = (uint8_t)count;
    }
    return outptr;
}

static uint8_t *encode_seedcmd(uint8_t *outptr, uint8_t *pastoutmem,
                               int repl_cnt)
{
    uint8_t byte;

    if (repl_cnt < 3)
        byte = (uint8_t)(0x80 | (8 * repl_cnt));
    else
        byte = 0x98;

    outptr = write_comp_byte(byte, outptr, pastoutmem);
    if (!outptr)
        return NULL;

    return encode_count2(repl_cnt, 3, outptr, pastoutmem);
}

static uint8_t *encode_runcmd(uint8_t *outptr, uint8_t *pastoutmem,
                              int location, unsigned int seedrow_count,
                              unsigned int run_count, uint8_t *new_color)
{
    uint8_t byte;

    if (seedrow_count <= 2)
        byte = (uint8_t)(8 * seedrow_count | 32 * location | 0x80);
    else
        byte = (uint8_t)(32 * location | 0x98);

    if (run_count <= 6)
        byte |= (uint8_t)run_count;
    else
        byte |= 7;

    outptr = write_comp_byte(byte, outptr, pastoutmem);
    if (!outptr)
        return NULL;

    outptr = encode_count2((int)seedrow_count, 3, outptr, pastoutmem);
    if (!outptr)
        return NULL;

    if (location == 0) {
        outptr = write_comp_byte(new_color[0], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(new_color[1], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(new_color[2], outptr, pastoutmem);
        if (!outptr)
            return NULL;
    }

    return encode_count2((int)run_count, 7, outptr, pastoutmem);
}

static uint8_t *encode_literal(uint8_t *outptr, uint8_t *pastoutmem,
                               uint8_t *color_ptr, int location,
                               unsigned int seedrow_count,
                               unsigned int run_count, uint8_t *new_color)
{
    uint8_t byte;

    byte = (uint8_t)(32 * location);
    if (seedrow_count <= 2)
        byte = (uint8_t)(8 * seedrow_count | byte);
    else
        byte |= 0x18;

    if (run_count <= 6)
        byte |= (uint8_t)run_count;
    else
        byte |= 7;

    outptr = write_comp_byte(byte, outptr, pastoutmem);
    if (!outptr)
        return NULL;

    outptr = encode_count2((int)seedrow_count, 3, outptr, pastoutmem);
    if (!outptr)
        return NULL;

    if (location == 0) {
        outptr = write_comp_byte(new_color[0], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(new_color[1], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(new_color[2], outptr, pastoutmem);
        if (!outptr)
            return NULL;
    }

    if (run_count >= 7) {
        for (int i = 0; i <= 6; i++) {
            outptr = write_comp_byte(color_ptr[0], outptr, pastoutmem);
            if (!outptr)
                return NULL;
            outptr = write_comp_byte(color_ptr[1], outptr, pastoutmem);
            if (!outptr)
                return NULL;
            outptr = write_comp_byte(color_ptr[2], outptr, pastoutmem);
            if (!outptr)
                return NULL;
            color_ptr += 3;
        }

        run_count -= 7;
        while (run_count > 0xFE) {
            run_count -= 0xFF;
            outptr = write_comp_byte(0xFF, outptr, pastoutmem);
            if (!outptr)
                return NULL;
            memcpy(outptr, color_ptr, 0xFF * 3);
            outptr += 0xFF * 3;
            color_ptr += 0xFF * 3;
        }
        outptr = write_comp_byte((uint8_t)run_count, outptr, pastoutmem);
        if (!outptr)
            return NULL;
    }

    for (unsigned int i = 0; i < run_count; i++) {
        outptr = write_comp_byte(color_ptr[0], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(color_ptr[1], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        outptr = write_comp_byte(color_ptr[2], outptr, pastoutmem);
        if (!outptr)
            return NULL;
        color_ptr += 3;
    }

    return outptr;
}

int HPJetReadyCompress(unsigned char *pCompressedData,
                       uint32_t *pCompressedDataLen,
                       unsigned char *InputData,
                       const uint32_t uiLogicalImageWidth,
                       const uint32_t uiLogicalImageHeight)
{
    int result;
    unsigned char *seedrow;
    uint8_t *cur_row;
    uint8_t *pCompressedDataEnd = &pCompressedData[*pCompressedDataLen];
    uint8_t *pCompressedDataOrig = pCompressedData;
    int colidx, seedrow_count, coldata_idx, location, run_count;
    uint8_t new_color[3] = {0, 0, 0};
    uint8_t cache[3] = {0xFF, 0xFF, 0xFF};

    if (InputData) {
        seedrow = (unsigned char *)calloc(3 * uiLogicalImageWidth, 1);
        if (seedrow) {
            memset(seedrow, 0xFF, 3 * uiLogicalImageWidth);

            for (uint32_t lineidx = 0; lineidx < uiLogicalImageHeight;
                 lineidx++) {
                cur_row = &InputData[3 * uiLogicalImageWidth * lineidx];
                colidx = 0;
                coldata_idx = 0;
                while ((uint32_t)colidx < uiLogicalImageWidth) {
                    seedrow_count = 0;
                    while ((uint32_t)colidx < uiLogicalImageWidth &&
                           cur_row[coldata_idx] == seedrow[coldata_idx] &&
                           cur_row[coldata_idx + 1] == seedrow[coldata_idx + 1] &&
                           cur_row[coldata_idx + 2] == seedrow[coldata_idx + 2]) {
                        seedrow_count++;
                        colidx++;
                        coldata_idx += 3;
                    }

                    if ((uint32_t)colidx == uiLogicalImageWidth) {
                        pCompressedData = encode_seedcmd(
                            pCompressedData, pCompressedDataEnd, seedrow_count);
                        break;
                    }

                    if ((uint32_t)colidx + 1 >= uiLogicalImageWidth ||
                        memcmp(&cur_row[coldata_idx],
                               &seedrow[coldata_idx + 3], 3)) {
                        if (colidx && !memcmp(&cur_row[coldata_idx],
                                              &cur_row[coldata_idx - 3], 3)) {
                            location = 1;
                        } else if (memcmp(&cur_row[coldata_idx], cache, 3)) {
                            location = 0;
                            memcpy(new_color, &cur_row[coldata_idx], 3);
                        } else {
                            location = 3;
                        }
                    } else {
                        location = 2;
                    }

                    if ((uint32_t)colidx + 1 >= uiLogicalImageWidth ||
                        memcmp(&cur_row[coldata_idx],
                               &cur_row[coldata_idx + 3], 3)) {
                        run_count = 0;
                        uint8_t *color_ptr = &cur_row[coldata_idx + 3];

                        coldata_idx += 3;
                        colidx++;
                        for (;;) {
                            if ((uint32_t)colidx >= uiLogicalImageWidth)
                                break;
                            if ((uint32_t)colidx + 1 >= uiLogicalImageWidth) {
                                run_count++;
                                colidx++;
                                coldata_idx += 3;
                                continue;
                            }
                            if (!memcmp(&cur_row[coldata_idx],
                                        &cur_row[coldata_idx + 3], 3))
                                break;
                            if (memcmp(&cur_row[coldata_idx],
                                       &seedrow[coldata_idx], 3)) {
                                run_count++;
                                colidx++;
                                coldata_idx += 3;
                                continue;
                            }
                            break;
                        }
                        pCompressedData = encode_literal(
                            pCompressedData, pCompressedDataEnd, color_ptr,
                            location, seedrow_count, run_count, new_color);
                    } else {
                        run_count = 0;
                        colidx++;
                        coldata_idx += 3;
                        while ((uint32_t)colidx + 1 < uiLogicalImageWidth &&
                               !memcmp(&cur_row[coldata_idx],
                                       &cur_row[coldata_idx + 3], 3)) {
                            run_count++;
                            coldata_idx += 3;
                            colidx++;
                        }
                        coldata_idx += 3;
                        colidx++;
                        pCompressedData = encode_runcmd(
                            pCompressedData, pCompressedDataEnd, location,
                            seedrow_count, run_count, new_color);
                    }
                    memcpy(cache, &cur_row[coldata_idx - 3], 3);
                }
                memcpy(seedrow, &InputData[3 * uiLogicalImageWidth * lineidx],
                       3 * uiLogicalImageWidth);
            }
            free(seedrow);
            if (pCompressedData <= pCompressedDataEnd) {
                *pCompressedDataLen = pCompressedData - pCompressedDataOrig;
                result = 0;
            } else {
                *pCompressedDataLen = 0;
                result = -1;
            }
        } else {
            result = -2;
        }
    } else {
        for (uint32_t i = 0; i < uiLogicalImageHeight; i++) {
            pCompressedData =
                encode_seedcmd(pCompressedData, pCompressedDataEnd,
                               (int)uiLogicalImageWidth);
        }
        *pCompressedDataLen = pCompressedData - pCompressedDataOrig;
        result = 0;
    }
    return result;
}
