/* Routines des objets. Une ligne par routine de l'original : des copies identiques mènent à la même fonction. La table de la boucle
 * des objets (object_table.c) et le registre du contrôle (tools/verification) en sont tirés. */
#ifndef HD_OBJECT_TABLE_H
#define HD_OBJECT_TABLE_H

#include "machine.h"

#define HD_OBJECT_ROUTINES(X) \
    X(0x0FB7B3, object_idle) \
    X(0x0FB7BE, object_0_02) \
    X(0x0FB803, object_0_04) \
    X(0x0FB828, object_0_05) \
    X(0x0FB862, object_0_06) \
    X(0x0FB8CD, object_0_07) \
    X(0x0FB8F2, object_0_08) \
    X(0x0FB92E, object_0_09) \
    X(0x0FB99E, object_idle) \
    X(0x0FB9BC, object_1_02) \
    X(0x0FBA49, object_1_03) \
    X(0x0FBAB6, object_1_04) \
    X(0x0FBAEF, object_1_06) \
    X(0x0FBB4D, object_1_07) \
    X(0x0FBBF1, object_1_08) \
    X(0x0FBC4C, object_1_09) \
    X(0x0FBCAB, object_1_0a) \
    X(0x0FBDE5, object_1_0b) \
    X(0x0FBDFD, object_1_0c) \
    X(0x0FBE1D, object_1_0d) \
    X(0x0FBE95, object_1_0e) \
    X(0x0FBEFC, object_idle) \
    X(0x0FBF07, object_2_02) \
    X(0x0FBF44, object_2_03) \
    X(0x0FBFA4, object_2_05) \
    X(0x0FBFE7, object_2_06) \
    X(0x0FC05C, object_3_01) \
    X(0x0FC080, object_3_02) \
    X(0x0FC0E3, object_3_0b) \
    X(0x0FC13E, object_3_04) \
    X(0x0FC2FC, object_3_03) \
    X(0x0FC328, object_3_06) \
    X(0x0FC3C9, object_3_07) \
    X(0x0FC3ED, object_3_08) \
    X(0x0FC40F, object_3_0a) \
    X(0x0FC431, object_3_0c) \
    X(0x0FC454, object_3_0e) \
    X(0x0FC4E0, object_idle) \
    X(0x0FC4E3, object_4_02) \
    X(0x0FC521, object_4_03) \
    X(0x0FC548, object_4_04) \
    X(0x0FC5AD, object_4_05) \
    X(0x0FC5F7, object_7_01) \
    X(0x0FC5FA, object_7_03) \
    X(0x0FC6FD, object_7_04) \
    X(0x0FC785, object_7_05) \
    X(0x0FC7AA, object_7_02) \
    X(0x0FC7DF, object_7_06) \
    X(0x0FC840, object_7_07) \
    X(0x0FC8A1, object_7_08) \
    X(0x0FC907, object_7_09) \
    X(0x0FC9BE, object_7_0a) \
    X(0x0FCA0D, object_5_01) \
    X(0x0FCAA1, object_5_03) \
    X(0x0FCACA, object_5_05) \
    X(0x0FCAF4, object_5_06) \
    X(0x0FCB22, object_5_07) \
    X(0x0FCB68, object_5_09) \
    X(0x0FCC1A, object_5_0a) \
    X(0x0FCC83, object_5_0c) \
    X(0x0FCEE8, object_5_0b) \
    X(0x0FD006, object_6_01) \
    X(0x0FD009, object_6_02) \
    X(0x0FD023, object_6_05) \
    X(0x0FD05B, object_6_06) \
    X(0x0FD0C4, object_6_07) \
    X(0x0FD0E2, object_6_08) \
    X(0x0FD189, object_6_09) \
    X(0x0FD1BE, object_6_0a) \
    X(0x0FD1F3, object_6_0b) \
    X(0x0FD22B, object_idle) \
    X(0x0FD236, object_6_0d) \
    X(0x0FD274, object_6_0e) \
    X(0x0FD2F1, object_6_0f) \
    X(0x0FD349, object_6_10) \
    X(0x0FD399, object_6_11) \
    X(0x0FD3CE, object_6_12) \
    X(0x0FD400, object_6_13) \
    X(0x0FD495, object_6_14) \
    X(0x0FD4DA, object_6_15) \
    X(0x0FD55A, object_8_01) \
    X(0x0FD55D, object_8_04) \
    X(0x0FD5D5, object_8_16) \
    X(0x0FD60E, object_8_02) \
    X(0x0FD651, object_8_03) \
    X(0x0FD67F, object_8_06) \
    X(0x0FD6E6, object_8_0a) \
    X(0x0FD739, object_8_0b) \
    X(0x0FD774, object_8_05) \
    X(0x0FD7BD, object_idle) \
    X(0x0FD7C0, object_8_08) \
    X(0x0FD7FF, object_8_09) \
    X(0x0FD83E, object_8_0c) \
    X(0x0FD87E, object_8_0f) \
    X(0x0FD88F, object_8_10) \
    X(0x0FD898, object_8_11) \
    X(0x0FD8BE, object_8_12) \
    X(0x0FD93D, object_8_14) \
    X(0x0FD962, object_8_15) \
    X(0x0FDA46, object_9_00) \
    X(0x0FDA85, object_9_01) \
    X(0x0FDB60, object_9_02) \
    X(0x0FDBB8, object_9_06) \
    X(0x0FDC08, object_9_0d) \
    X(0x0FDC2D, object_9_0b) \
    X(0x0FDC65, object_9_0c) \
    X(0x0FDC87, object_9_09) \
    X(0x0FDCAC, object_9_08) \
    X(0x0FDD07, object_9_0e) \
    X(0x0FDD54, object_9_0f) \
    X(0x0FDDA2, object_9_10) \
    X(0x0FDDEF, object_9_11) \
    X(0x0FDE3A, object_9_12) \
    X(0x0FDE86, object_9_13) \
    X(0x0FDED2, object_9_14) \
    X(0x0FDF1D, object_9_15) \
    X(0x0FDF5E, object_9_16) \
    X(0x0FDFD8, object_9_17) \
    X(0x0FE02D, object_9_18) \
    X(0x0FE082, object_9_19) \
    X(0x0FE13B, object_a_00) \
    X(0x0FE162, object_a_01) \
    X(0x0FE198, object_a_17) \
    X(0x0FE234, object_a_18) \
    X(0x0FE278, object_a_02) \
    X(0x0FE2B0, object_a_20) \
    X(0x0FE302, object_a_21) \
    X(0x0FE330, object_a_22) \
    X(0x0FE3C5, object_a_23) \
    X(0x0FE47D, object_a_03) \
    X(0x0FE494, object_a_10) \
    X(0x0FE4A5, object_a_11) \
    X(0x0FE4B6, object_a_11) \
    X(0x0FE4C7, object_a_0f) \
    X(0x0FE520, object_a_06) \
    X(0x0FE547, object_idle) \
    X(0x0FE54A, object_idle) \
    X(0x0FE54D, object_idle) \
    X(0x0FE550, object_idle) \
    X(0x0FE553, object_idle) \
    X(0x0FE556, object_idle) \
    X(0x0FE559, object_a_0d) \
    X(0x0FE580, object_a_13) \
    X(0x0FE591, object_a_13) \
    X(0x0FE5A2, object_a_15) \
    X(0x0FE613, object_a_16) \
    X(0x0FE752, object_a_19) \
    X(0x0FE78A, object_a_1c) \
    X(0x0FE7B1, object_a_1d) \
    X(0x0FE7C9, object_a_1e) \
    X(0x0FE857, object_a_1f)

#define OBJECT(address, name) void name(hd_machine *m, uint16_t object);
HD_OBJECT_ROUTINES(OBJECT)
#undef OBJECT

void object_run(hd_machine *m, uint16_t object);

#endif
