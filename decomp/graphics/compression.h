/* Les quatre décompressions du jeu. Formats : docs/asset_formats.md. */
#ifndef HD_COMPRESSION_H
#define HD_COMPRESSION_H

#include "machine.h"

void lzss_decode(hd_machine *m, uint32_t source);
void sa1_command_07_lzss(hd_machine *m);
void sa1_command_11_rle(hd_machine *m);
void sa1_command_13_lz16(hd_machine *m);

#endif
