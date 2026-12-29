/* Host-only replacements for the board headers in includes.h. */
#ifndef INCLUDES_PRESENT
#define INCLUDES_PRESENT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WHITE 0xFFFFu
void ILI9341_BlitRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t *p);
#endif
