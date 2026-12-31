/* États propres à un personnage, ou à quelques-uns. Une ligne par routine de l'original : des copies identiques mènent à la
 * même fonction. La table de l'enchaînement (states.c) et le registre du contrôle (tools/verification) en sont tirés. */
#ifndef HD_CHARACTERS_H
#define HD_CHARACTERS_H

#include "machine.h"

#define HD_CHARACTER_STATES(X) \
    X(0x0FE897, piccolo_mr_buu_state_0a) \
    X(0x0FE8C7, mr_buu_state_0c) \
    X(0x0FE913, mr_buu_state_19) \
    X(0x0FE965, mr_buu_state_1b) \
    X(0x0FE9E7, mr_buu_state_1c) \
    X(0x0FEAB0, shared_state_a9) \
    X(0x0FEABC, mr_buu_state_3e) \
    X(0x0FEAC8, mr_buu_state_82) \
    X(0x0FEBE8, mr_buu_state_94) \
    X(0x0FEBFC, mr_buu_state_95) \
    X(0x0FEC56, shared_state_b2) \
    X(0x0FEC60, mr_buu_state_9d) \
    X(0x0FEE42, mr_buu_state_9e) \
    X(0x0FEEBB, mr_buu_state_a1) \
    X(0x0FEF31, mr_buu_state_a4) \
    X(0x0FEF7E, shared_state_b2) \
    X(0x0FEF88, mr_buu_state_b1) \
    X(0x0FF2B3, mr_buu_state_a6) \
    X(0x0FF336, mr_buu_state_a8) \
    X(0x0FF3E8, mr_buu_state_aa) \
    X(0x0FF48C, shared_state_a9) \
    X(0x0FF498, mr_buu_state_ac) \
    X(0x0FF4DF, mr_buu_state_ad) \
    X(0x0FF589, mr_buu_state_c0) \
    X(0x0FF5B7, mr_buu_state_c1) \
    X(0x0FF5F2, mr_buu_state_c2) \
    X(0x0FF62A, vegeta_mr_buu_state_c3) \
    X(0x0FF654, mr_buu_state_c4) \
    X(0x0FF68F, mr_buu_state_ca) \
    X(0x0FF6D0, mr_buu_state_d3) \
    X(0x0FF751, shared_state_a9) \
    X(0x0FF75D, mr_buu_state_ae) \
    X(0x0FF827, mr_buu_state_af) \
    X(0x10ADAD, freezer_state_0a) \
    X(0x10ADF5, freezer_cell_state_6b) \
    X(0x10AE35, freezer_state_61) \
    X(0x10AE5F, gotenks_vegetto_freezer_state_0c) \
    X(0x10AF0A, gohan_freezer_state_1b) \
    X(0x10B057, freezer_state_23) \
    X(0x10B06C, freezer_state_3c) \
    X(0x10B0EE, freezer_state_3e) \
    X(0x10B0FC, freezer_state_82) \
    X(0x10B10A, gotenks_freezer_state_92) \
    X(0x10B15A, freezer_state_93) \
    X(0x10B1B0, freezer_state_95) \
    X(0x10B22C, freezer_state_9b) \
    X(0x10B241, freezer_state_9d) \
    X(0x10B25B, freezer_state_9e) \
    X(0x10B4A3, freezer_state_9f) \
    X(0x10B51B, freezer_state_a0) \
    X(0x10B599, freezer_state_a1) \
    X(0x10B611, shared_state_a9) \
    X(0x10B61D, freezer_state_a4) \
    X(0x10B6C5, freezer_state_a5) \
    X(0x10B733, freezer_state_a6) \
    X(0x10B767, freezer_state_a7) \
    X(0x10B788, freezer_state_a8) \
    X(0x10B7E4, freezer_state_aa) \
    X(0x10B978, freezer_state_ab) \
    X(0x10B9D4, freezer_state_ac) \
    X(0x10BA2B, freezer_state_ad) \
    X(0x10BAB2, freezer_state_ae) \
    X(0x10BB55, freezer_state_af) \
    X(0x10BC9C, freezer_state_c0) \
    X(0x10BCCA, freezer_state_c1) \
    X(0x10BD05, freezer_state_c2) \
    X(0x10BD35, freezer_state_c3) \
    X(0x10BD5F, freezer_state_c8) \
    X(0x10BD89, freezer_state_c9) \
    X(0x10BDC4, freezer_state_ca) \
    X(0x10BE43, freezer_state_cc) \
    X(0x10BE73, freezer_state_cd) \
    X(0x10BEEC, freezer_state_ce) \
    X(0x10BF48, freezer_state_d0) \
    X(0x10BFBA, freezer_state_d3) \
    X(0x10C036, freezer_state_d4) \
    X(0x10C10E, cell_state_0a) \
    X(0x10C162, cell_state_0c) \
    X(0x10C1D6, cell_state_3c) \
    X(0x10C28D, cell_state_3e) \
    X(0x10C308, cell_state_82) \
    X(0x10C316, cell_state_9d) \
    X(0x10C48A, cell_state_9a) \
    X(0x10C4B2, goku_cell_state_9f) \
    X(0x10C4E5, cell_state_a2) \
    X(0x10C57B, cell_state_a4) \
    X(0x10C5C1, cell_state_a5) \
    X(0x10C60E, cell_state_a6) \
    X(0x10C763, cell_state_a8) \
    X(0x10C7B8, cell_state_a9) \
    X(0x10C811, cell_state_aa) \
    X(0x10C8FA, cell_state_ab) \
    X(0x10C929, cell_state_ac) \
    X(0x10CB1A, cell_state_ad) \
    X(0x10CDC5, cell_state_c0) \
    X(0x10CDF7, cell_state_c0) \
    X(0x10CE29, cell_state_c2) \
    X(0x10CE4C, cell_state_c3) \
    X(0x10CE6F, cell_state_c8) \
    X(0x10CEE4, cell_state_ca) \
    X(0x10CF59, cell_state_d1) \
    X(0x10D027, cell_state_d2) \
    X(0x10D0FF, buu_state_0a) \
    X(0x10D155, buu_state_0c) \
    X(0x10D1C1, buu_state_3e) \
    X(0x10D1CF, goku_buu_state_82) \
    X(0x10D1D9, buu_state_90) \
    X(0x10D1EF, buu_state_92) \
    X(0x10D236, buu_state_93) \
    X(0x10D291, buu_state_94) \
    X(0x10D2A9, buu_state_97) \
    X(0x10D2D1, buu_state_b5) \
    X(0x10D307, buu_state_9d) \
    X(0x10D411, buu_state_a8) \
    X(0x10D46C, buu_state_a9) \
    X(0x10D5B7, buu_state_af) \
    X(0x10D5BB, buu_state_b0) \
    X(0x10D69B, shared_state_b2) \
    X(0x10D6A5, buu_state_b4) \
    X(0x10D845, buu_state_b2) \
    X(0x10D8B5, buu_state_b3) \
    X(0x10D8EB, buu_state_b6) \
    X(0x10D9A1, buu_state_b7) \
    X(0x10DA49, buu_state_b8) \
    X(0x10DD92, buu_state_c0) \
    X(0x10DDD9, buu_state_c1) \
    X(0x10DE14, buu_state_c2) \
    X(0x10DE3E, buu_state_c3) \
    X(0x10DE68, buu_state_c4) \
    X(0x10DEA3, buu_state_c8) \
    X(0x10DECD, buu_state_c4) \
    X(0x10DF08, buu_state_ca) \
    X(0x10DF32, buu_state_d0) \
    X(0x10DF85, buu_state_d1) \
    X(0x10DF9F, buu_state_f4) \
    X(0x10DFE9, buu_state_f6) \
    X(0x208004, goku_vegeta_cell_state_0a) \
    X(0x208058, goku_state_3c) \
    X(0x208097, goku_state_3f) \
    X(0x2080D6, goku_state_3e) \
    X(0x20810A, shared_state_a9) \
    X(0x208116, goku_state_ab) \
    X(0x20813C, goku_state_d4) \
    X(0x208182, shared_state_0c) \
    X(0x2081D9, goku_buu_state_82) \
    X(0x2081E3, goku_state_9d) \
    X(0x208325, goku_cell_state_9f) \
    X(0x208358, goku_state_a0) \
    X(0x208388, goku_vegeta_state_a1) \
    X(0x2083BB, goku_state_a8) \
    X(0x208447, goku_state_aa) \
    X(0x208530, goku_state_9c) \
    X(0x208560, goku_state_9e) \
    X(0x208590, goku_state_a2) \
    X(0x2085E2, goku_state_a4) \
    X(0x208663, goku_state_a5) \
    X(0x2086CF, goku_state_a6) \
    X(0x208727, goku_state_a7) \
    X(0x208771, goku_state_ac) \
    X(0x2087BC, goku_state_b1) \
    X(0x2087FF, goku_state_c8) \
    X(0x20882A, goku_state_c9) \
    X(0x20885C, goku_state_ca) \
    X(0x20888E, goku_state_ce) \
    X(0x2088EB, goku_state_d0) \
    X(0x208943, goku_state_d1) \
    X(0x208988, goku_state_ad) \
    X(0x208A29, goku_state_ae) \
    X(0x209074, goku_gohan_vegetto_state_c0) \
    X(0x2090A6, goku_state_c1) \
    X(0x2090D8, goku_state_c2) \
    X(0x209114, goku_state_c3) \
    X(0x209139, vegeta_state_03) \
    X(0x209162, goku_vegeta_cell_state_0a) \
    X(0x2091B6, vegeta_state_0c) \
    X(0x20920D, vegeta_state_3c) \
    X(0x209257, vegeta_state_3e) \
    X(0x209272, vegeta_state_82) \
    X(0x209280, vegeta_state_93) \
    X(0x2092C9, vegeta_state_95) \
    X(0x2092DF, vegeta_state_9c) \
    X(0x209385, vegeta_state_9d) \
    X(0x2095B1, vegeta_state_9e) \
    X(0x20967F, vegeta_state_9f) \
    X(0x209706, goku_vegeta_state_a1) \
    X(0x209739, vegeta_state_a2) \
    X(0x2097C7, vegeta_state_a4) \
    X(0x209885, vegeta_state_a5) \
    X(0x20993A, vegeta_state_a6) \
    X(0x209978, vegeta_state_a7) \
    X(0x2099D7, shared_state_a9) \
    X(0x2099E3, vegeta_state_a9) \
    X(0x209A09, vegeta_state_ab) \
    X(0x209A43, vegeta_state_ac) \
    X(0x209AFA, vegeta_state_b5) \
    X(0x209B3B, vegeta_state_ad) \
    X(0x209B5A, shared_state_a9) \
    X(0x209B66, vegeta_state_ae) \
    X(0x209D29, vegeta_state_af) \
    X(0x209DB6, vegeta_state_b2) \
    X(0x20A020, shared_state_a9) \
    X(0x20A02C, vegeta_state_b1) \
    X(0x20A076, vegeta_state_c0) \
    X(0x20A0A9, vegeta_state_c1) \
    X(0x20A0D6, vegeta_state_c2) \
    X(0x20A100, vegeta_mr_buu_state_c3) \
    X(0x20A12A, vegeta_state_c4) \
    X(0x20A15D, vegeta_state_c8) \
    X(0x20A190, vegeta_state_c9) \
    X(0x20A1C3, vegeta_state_cb) \
    X(0x20A200, vegeta_state_cc) \
    X(0x20A2BE, vegeta_state_cd) \
    X(0x20A31F, vegeta_state_d2) \
    X(0x20A334, vegeta_state_ad) \
    X(0x20A353, vegeta_state_d6) \
    X(0x20A39D, shared_state_0c) \
    X(0x20A3F4, gohan_freezer_state_1b) \
    X(0x20A478, gohan_state_3c) \
    X(0x20A4E3, gohan_state_aa) \
    X(0x20A5B3, gohan_state_69) \
    X(0x20A60B, gohan_state_82) \
    X(0x20A619, gohan_state_9d) \
    X(0x20A73E, gohan_state_a4) \
    X(0x20A742, gohan_state_cc) \
    X(0x20A7A4, gohan_state_a5) \
    X(0x20A7E4, gohan_state_a6) \
    X(0x20A877, gohan_state_a7) \
    X(0x20A8D9, gohan_state_a8) \
    X(0x20A9C0, gohan_state_a9) \
    X(0x20AF4A, gohan_state_ac) \
    X(0x20B033, goku_gohan_vegetto_state_c0) \
    X(0x20B065, gohan_state_c1) \
    X(0x20B095, gohan_state_c2) \
    X(0x20B0BA, gohan_state_c3) \
    X(0x20B0DF, gohan_state_c9) \
    X(0x20B10F, gohan_state_ca) \
    X(0x20B144, gohan_state_a2) \
    X(0x20B174, gohan_state_ce) \
    X(0x20B1E3, gohan_state_d0) \
    X(0x20B280, gohan_state_d1) \
    X(0x20B2CE, gohan_state_d6) \
    X(0x20B2FD, shared_state_a9) \
    X(0x20B309, shared_state_a9) \
    X(0x20B315, gohan_state_d4) \
    X(0x20B33F, shared_state_a9) \
    X(0x20B34B, gohan_vegetto_state_94) \
    X(0x20B357, gohan_state_a1) \
    X(0x20B38C, gohan_state_ae) \
    X(0x20B68B, gohan_gotenks_state_0a) \
    X(0x20B6E1, gotenks_vegetto_freezer_state_0c) \
    X(0x20B738, gotenks_state_3c) \
    X(0x20B803, gotenks_state_3e) \
    X(0x20B93C, gotenks_state_82) \
    X(0x20B94A, gotenks_state_3f) \
    X(0x20B9AE, gotenks_freezer_state_92) \
    X(0x20BA00, gotenks_state_93) \
    X(0x20BA52, gotenks_state_94) \
    X(0x20BA6A, gotenks_state_95) \
    X(0x20BAD6, gotenks_state_a1) \
    X(0x20BB09, gotenks_state_a5) \
    X(0x20BB7F, shared_state_a9) \
    X(0x20BB8B, gotenks_state_a7) \
    X(0x20BC5E, gotenks_state_a8) \
    X(0x20BD1A, gotenks_state_a9) \
    X(0x20BD26, gotenks_state_aa) \
    X(0x20BD5A, gohan_gotenks_state_9e) \
    X(0x20BE10, gotenks_state_ac) \
    X(0x20BE38, gotenks_state_ad) \
    X(0x20BE96, gotenks_state_ae) \
    X(0x20BEBE, gotenks_state_b6) \
    X(0x20C155, gotenks_state_af) \
    X(0x20C1F9, gotenks_state_b0) \
    X(0x20C278, gotenks_state_a9) \
    X(0x20C284, shared_state_b2) \
    X(0x20C28E, gotenks_state_b3) \
    X(0x20C2DF, gotenks_state_b4) \
    X(0x20C36E, gotenks_vegetto_state_b5) \
    X(0x20C3AC, gotenks_state_c0) \
    X(0x20C3DA, gotenks_state_c1) \
    X(0x20C408, gotenks_state_c2) \
    X(0x20C42F, gotenks_state_c3) \
    X(0x20C456, gohan_gotenks_state_c4) \
    X(0x20C484, gotenks_state_ce) \
    X(0x20C499, gotenks_state_d0) \
    X(0x20C4AE, gotenks_state_d1) \
    X(0x20C504, gotenks_vegetto_state_d2) \
    X(0x20C522, gotenks_state_d4) \
    X(0x20C5A1, shared_state_b2) \
    X(0x20C5AB, gotenks_state_d8) \
    X(0x20C5ED, gotenks_state_da) \
    X(0x20C637, vegetto_state_0a) \
    X(0x20C687, vegetto_state_0c) \
    X(0x20C6E0, vegetto_state_95) \
    X(0x20C758, vegetto_state_aa) \
    X(0x20C806, vegetto_state_a7) \
    X(0x20C85C, vegetto_state_cf) \
    X(0x20C8A2, vegetto_state_a4) \
    X(0x20C909, vegetto_state_cc) \
    X(0x20C95A, vegetto_state_93) \
    X(0x20C98A, vegetto_state_a5) \
    X(0x20C98E, vegetto_state_cd) \
    X(0x20C9EA, vegetto_state_a6) \
    X(0x20CB49, shared_state_b2) \
    X(0x20CB53, vegetto_state_ce) \
    X(0x20CC0D, vegetto_state_a8) \
    X(0x20CC68, vegetto_state_a9) \
    X(0x20CCFC, vegetto_state_d0) \
    X(0x20CD51, vegetto_state_d1) \
    X(0x20CDE1, vegetto_state_c1) \
    X(0x20CE13, goku_gohan_vegetto_state_c0) \
    X(0x20CE45, vegetto_state_c2) \
    X(0x20CE6A, vegetto_state_c3) \
    X(0x20CEA1, vegetto_state_cb) \
    X(0x20CED3, vegetto_state_9d) \
    X(0x20D0BE, vegetto_state_af) \
    X(0x20D102, shared_state_a9) \
    X(0x20D10E, gohan_vegetto_state_94) \
    X(0x20D11A, vegetto_state_d4) \
    X(0x20D172, vegetto_state_d5) \
    X(0x20D202, vegetto_state_b0) \
    X(0x20D28E, vegetto_state_b1) \
    X(0x20D817, shared_state_a9) \
    X(0x20D823, vegetto_state_ae) \
    X(0x20D90C, vegetto_state_3c) \
    X(0x20D93E, piccolo_mr_buu_state_0a) \
    X(0x20D96E, shared_state_0c) \
    X(0x20D9C5, piccolo_state_3c) \
    X(0x20DA17, piccolo_state_3e) \
    X(0x20DA35, piccolo_state_82) \
    X(0x20DA5B, piccolo_state_93) \
    X(0x20DA73, piccolo_state_9d) \
    X(0x20DC1B, piccolo_state_9e) \
    X(0x20DC60, piccolo_state_a1) \
    X(0x20DC93, piccolo_state_a2) \
    X(0x20DCEC, piccolo_state_a4) \
    X(0x20E06E, piccolo_state_a5) \
    X(0x20E0B0, piccolo_state_a8) \
    X(0x20E0C7, piccolo_state_ab) \
    X(0x20E0F2, piccolo_state_ac) \
    X(0x20E11D, piccolo_state_ad) \
    X(0x20E169, piccolo_state_ae) \
    X(0x20E1AB, piccolo_state_b1) \
    X(0x20E1C2, piccolo_state_b4) \
    X(0x20E1ED, piccolo_state_b5) \
    X(0x20E218, piccolo_state_b6) \
    X(0x20E264, piccolo_state_b7) \
    X(0x20E2A7, piccolo_state_b8) \
    X(0x20E3E7, shared_state_a9) \
    X(0x20E3F3, piccolo_state_bc) \
    X(0x20E4C6, piccolo_state_b9) \
    X(0x20E5DB, piccolo_state_d6) \
    X(0x20E605, piccolo_state_be) \
    X(0x20E6D6, piccolo_state_bf) \
    X(0x20E9A6, piccolo_state_c0) \
    X(0x20E9D8, piccolo_state_c1) \
    X(0x20EA0A, piccolo_state_c2) \
    X(0x20EA41, piccolo_state_c3) \
    X(0x20EA88, piccolo_state_cd) \
    X(0x20EAB2, piccolo_state_d0) \
    X(0x20EAC9, piccolo_state_d8) \
    X(0x20EB76, piccolo_state_d9)

void buu_state_0a(hd_machine *m, uint16_t fighter);
void buu_state_0c(hd_machine *m, uint16_t fighter);
void buu_state_3e(hd_machine *m, uint16_t fighter);
void buu_state_90(hd_machine *m, uint16_t fighter);
void buu_state_92(hd_machine *m, uint16_t fighter);
void buu_state_93(hd_machine *m, uint16_t fighter);
void buu_state_94(hd_machine *m, uint16_t fighter);
void buu_state_97(hd_machine *m, uint16_t fighter);
void buu_state_9d(hd_machine *m, uint16_t fighter);
void buu_state_a8(hd_machine *m, uint16_t fighter);
void buu_state_a9(hd_machine *m, uint16_t fighter);
void buu_state_af(hd_machine *m, uint16_t fighter);
void buu_state_b0(hd_machine *m, uint16_t fighter);
void buu_state_b2(hd_machine *m, uint16_t fighter);
void buu_state_b3(hd_machine *m, uint16_t fighter);
void buu_state_b4(hd_machine *m, uint16_t fighter);
void buu_state_b5(hd_machine *m, uint16_t fighter);
void buu_state_b6(hd_machine *m, uint16_t fighter);
void buu_state_b7(hd_machine *m, uint16_t fighter);
void buu_state_b8(hd_machine *m, uint16_t fighter);
void buu_state_c0(hd_machine *m, uint16_t fighter);
void buu_state_c1(hd_machine *m, uint16_t fighter);
void buu_state_c2(hd_machine *m, uint16_t fighter);
void buu_state_c3(hd_machine *m, uint16_t fighter);
void buu_state_c4(hd_machine *m, uint16_t fighter);
void buu_state_c8(hd_machine *m, uint16_t fighter);
void buu_state_ca(hd_machine *m, uint16_t fighter);
void buu_state_d0(hd_machine *m, uint16_t fighter);
void buu_state_d1(hd_machine *m, uint16_t fighter);
void buu_state_f4(hd_machine *m, uint16_t fighter);
void buu_state_f6(hd_machine *m, uint16_t fighter);
void cell_state_0a(hd_machine *m, uint16_t fighter);
void cell_state_0c(hd_machine *m, uint16_t fighter);
void cell_state_3c(hd_machine *m, uint16_t fighter);
void cell_state_3e(hd_machine *m, uint16_t fighter);
void cell_state_82(hd_machine *m, uint16_t fighter);
void cell_state_9a(hd_machine *m, uint16_t fighter);
void cell_state_9d(hd_machine *m, uint16_t fighter);
void cell_state_a2(hd_machine *m, uint16_t fighter);
void cell_state_a4(hd_machine *m, uint16_t fighter);
void cell_state_a5(hd_machine *m, uint16_t fighter);
void cell_state_a6(hd_machine *m, uint16_t fighter);
void cell_state_a8(hd_machine *m, uint16_t fighter);
void cell_state_a9(hd_machine *m, uint16_t fighter);
void cell_state_aa(hd_machine *m, uint16_t fighter);
void cell_state_ab(hd_machine *m, uint16_t fighter);
void cell_state_ac(hd_machine *m, uint16_t fighter);
void cell_state_ad(hd_machine *m, uint16_t fighter);
void cell_state_c0(hd_machine *m, uint16_t fighter);
void cell_state_c2(hd_machine *m, uint16_t fighter);
void cell_state_c3(hd_machine *m, uint16_t fighter);
void cell_state_c8(hd_machine *m, uint16_t fighter);
void cell_state_ca(hd_machine *m, uint16_t fighter);
void cell_state_d1(hd_machine *m, uint16_t fighter);
void cell_state_d2(hd_machine *m, uint16_t fighter);
void freezer_cell_state_6b(hd_machine *m, uint16_t fighter);
void freezer_state_0a(hd_machine *m, uint16_t fighter);
void freezer_state_23(hd_machine *m, uint16_t fighter);
void freezer_state_3c(hd_machine *m, uint16_t fighter);
void freezer_state_3e(hd_machine *m, uint16_t fighter);
void freezer_state_61(hd_machine *m, uint16_t fighter);
void freezer_state_82(hd_machine *m, uint16_t fighter);
void freezer_state_93(hd_machine *m, uint16_t fighter);
void freezer_state_95(hd_machine *m, uint16_t fighter);
void freezer_state_9b(hd_machine *m, uint16_t fighter);
void freezer_state_9d(hd_machine *m, uint16_t fighter);
void freezer_state_9e(hd_machine *m, uint16_t fighter);
void freezer_state_9f(hd_machine *m, uint16_t fighter);
void freezer_state_a0(hd_machine *m, uint16_t fighter);
void freezer_state_a1(hd_machine *m, uint16_t fighter);
void freezer_state_a4(hd_machine *m, uint16_t fighter);
void freezer_state_a5(hd_machine *m, uint16_t fighter);
void freezer_state_a6(hd_machine *m, uint16_t fighter);
void freezer_state_a7(hd_machine *m, uint16_t fighter);
void freezer_state_a8(hd_machine *m, uint16_t fighter);
void freezer_state_aa(hd_machine *m, uint16_t fighter);
void freezer_state_ab(hd_machine *m, uint16_t fighter);
void freezer_state_ac(hd_machine *m, uint16_t fighter);
void freezer_state_ad(hd_machine *m, uint16_t fighter);
void freezer_state_ae(hd_machine *m, uint16_t fighter);
void freezer_state_af(hd_machine *m, uint16_t fighter);
void freezer_state_c0(hd_machine *m, uint16_t fighter);
void freezer_state_c1(hd_machine *m, uint16_t fighter);
void freezer_state_c2(hd_machine *m, uint16_t fighter);
void freezer_state_c3(hd_machine *m, uint16_t fighter);
void freezer_state_c8(hd_machine *m, uint16_t fighter);
void freezer_state_c9(hd_machine *m, uint16_t fighter);
void freezer_state_ca(hd_machine *m, uint16_t fighter);
void freezer_state_cc(hd_machine *m, uint16_t fighter);
void freezer_state_cd(hd_machine *m, uint16_t fighter);
void freezer_state_ce(hd_machine *m, uint16_t fighter);
void freezer_state_d0(hd_machine *m, uint16_t fighter);
void freezer_state_d3(hd_machine *m, uint16_t fighter);
void freezer_state_d4(hd_machine *m, uint16_t fighter);
void gohan_freezer_state_1b(hd_machine *m, uint16_t fighter);
void gohan_gotenks_state_0a(hd_machine *m, uint16_t fighter);
void gohan_gotenks_state_9e(hd_machine *m, uint16_t fighter);
void gohan_gotenks_state_c4(hd_machine *m, uint16_t fighter);
void gohan_state_3c(hd_machine *m, uint16_t fighter);
void gohan_state_69(hd_machine *m, uint16_t fighter);
void gohan_state_82(hd_machine *m, uint16_t fighter);
void gohan_state_9d(hd_machine *m, uint16_t fighter);
void gohan_state_a1(hd_machine *m, uint16_t fighter);
void gohan_state_a2(hd_machine *m, uint16_t fighter);
void gohan_state_a4(hd_machine *m, uint16_t fighter);
void gohan_state_a5(hd_machine *m, uint16_t fighter);
void gohan_state_a6(hd_machine *m, uint16_t fighter);
void gohan_state_a7(hd_machine *m, uint16_t fighter);
void gohan_state_a8(hd_machine *m, uint16_t fighter);
void gohan_state_a9(hd_machine *m, uint16_t fighter);
void gohan_state_aa(hd_machine *m, uint16_t fighter);
void gohan_state_ac(hd_machine *m, uint16_t fighter);
void gohan_state_ae(hd_machine *m, uint16_t fighter);
void gohan_state_c1(hd_machine *m, uint16_t fighter);
void gohan_state_c2(hd_machine *m, uint16_t fighter);
void gohan_state_c3(hd_machine *m, uint16_t fighter);
void gohan_state_c9(hd_machine *m, uint16_t fighter);
void gohan_state_ca(hd_machine *m, uint16_t fighter);
void gohan_state_cc(hd_machine *m, uint16_t fighter);
void gohan_state_ce(hd_machine *m, uint16_t fighter);
void gohan_state_d0(hd_machine *m, uint16_t fighter);
void gohan_state_d1(hd_machine *m, uint16_t fighter);
void gohan_state_d4(hd_machine *m, uint16_t fighter);
void gohan_state_d6(hd_machine *m, uint16_t fighter);
void gohan_vegetto_state_94(hd_machine *m, uint16_t fighter);
void goku_buu_state_82(hd_machine *m, uint16_t fighter);
void goku_cell_state_9f(hd_machine *m, uint16_t fighter);
void goku_gohan_vegetto_state_c0(hd_machine *m, uint16_t fighter);
void goku_state_3c(hd_machine *m, uint16_t fighter);
void goku_state_3e(hd_machine *m, uint16_t fighter);
void goku_state_3f(hd_machine *m, uint16_t fighter);
void goku_state_9c(hd_machine *m, uint16_t fighter);
void goku_state_9d(hd_machine *m, uint16_t fighter);
void goku_state_9e(hd_machine *m, uint16_t fighter);
void goku_state_a0(hd_machine *m, uint16_t fighter);
void goku_state_a2(hd_machine *m, uint16_t fighter);
void goku_state_a4(hd_machine *m, uint16_t fighter);
void goku_state_a5(hd_machine *m, uint16_t fighter);
void goku_state_a6(hd_machine *m, uint16_t fighter);
void goku_state_a7(hd_machine *m, uint16_t fighter);
void goku_state_a8(hd_machine *m, uint16_t fighter);
void goku_state_aa(hd_machine *m, uint16_t fighter);
void goku_state_ab(hd_machine *m, uint16_t fighter);
void goku_state_ac(hd_machine *m, uint16_t fighter);
void goku_state_ad(hd_machine *m, uint16_t fighter);
void goku_state_ae(hd_machine *m, uint16_t fighter);
void goku_state_b1(hd_machine *m, uint16_t fighter);
void goku_state_c1(hd_machine *m, uint16_t fighter);
void goku_state_c2(hd_machine *m, uint16_t fighter);
void goku_state_c3(hd_machine *m, uint16_t fighter);
void goku_state_c8(hd_machine *m, uint16_t fighter);
void goku_state_c9(hd_machine *m, uint16_t fighter);
void goku_state_ca(hd_machine *m, uint16_t fighter);
void goku_state_ce(hd_machine *m, uint16_t fighter);
void goku_state_d0(hd_machine *m, uint16_t fighter);
void goku_state_d1(hd_machine *m, uint16_t fighter);
void goku_state_d4(hd_machine *m, uint16_t fighter);
void goku_vegeta_cell_state_0a(hd_machine *m, uint16_t fighter);
void goku_vegeta_state_a1(hd_machine *m, uint16_t fighter);
void gotenks_freezer_state_92(hd_machine *m, uint16_t fighter);
void gotenks_state_3c(hd_machine *m, uint16_t fighter);
void gotenks_state_3e(hd_machine *m, uint16_t fighter);
void gotenks_state_3f(hd_machine *m, uint16_t fighter);
void gotenks_state_82(hd_machine *m, uint16_t fighter);
void gotenks_state_93(hd_machine *m, uint16_t fighter);
void gotenks_state_94(hd_machine *m, uint16_t fighter);
void gotenks_state_95(hd_machine *m, uint16_t fighter);
void gotenks_state_a1(hd_machine *m, uint16_t fighter);
void gotenks_state_a5(hd_machine *m, uint16_t fighter);
void gotenks_state_a7(hd_machine *m, uint16_t fighter);
void gotenks_state_a8(hd_machine *m, uint16_t fighter);
void gotenks_state_a9(hd_machine *m, uint16_t fighter);
void gotenks_state_aa(hd_machine *m, uint16_t fighter);
void gotenks_state_ac(hd_machine *m, uint16_t fighter);
void gotenks_state_ad(hd_machine *m, uint16_t fighter);
void gotenks_state_ae(hd_machine *m, uint16_t fighter);
void gotenks_state_af(hd_machine *m, uint16_t fighter);
void gotenks_state_b0(hd_machine *m, uint16_t fighter);
void gotenks_state_b3(hd_machine *m, uint16_t fighter);
void gotenks_state_b4(hd_machine *m, uint16_t fighter);
void gotenks_state_b6(hd_machine *m, uint16_t fighter);
void gotenks_state_c0(hd_machine *m, uint16_t fighter);
void gotenks_state_c1(hd_machine *m, uint16_t fighter);
void gotenks_state_c2(hd_machine *m, uint16_t fighter);
void gotenks_state_c3(hd_machine *m, uint16_t fighter);
void gotenks_state_ce(hd_machine *m, uint16_t fighter);
void gotenks_state_d0(hd_machine *m, uint16_t fighter);
void gotenks_state_d1(hd_machine *m, uint16_t fighter);
void gotenks_state_d4(hd_machine *m, uint16_t fighter);
void gotenks_state_d8(hd_machine *m, uint16_t fighter);
void gotenks_state_da(hd_machine *m, uint16_t fighter);
void gotenks_vegetto_freezer_state_0c(hd_machine *m, uint16_t fighter);
void gotenks_vegetto_state_b5(hd_machine *m, uint16_t fighter);
void gotenks_vegetto_state_d2(hd_machine *m, uint16_t fighter);
void mr_buu_state_0c(hd_machine *m, uint16_t fighter);
void mr_buu_state_19(hd_machine *m, uint16_t fighter);
void mr_buu_state_1b(hd_machine *m, uint16_t fighter);
void mr_buu_state_1c(hd_machine *m, uint16_t fighter);
void mr_buu_state_3e(hd_machine *m, uint16_t fighter);
void mr_buu_state_82(hd_machine *m, uint16_t fighter);
void mr_buu_state_94(hd_machine *m, uint16_t fighter);
void mr_buu_state_95(hd_machine *m, uint16_t fighter);
void mr_buu_state_9d(hd_machine *m, uint16_t fighter);
void mr_buu_state_9e(hd_machine *m, uint16_t fighter);
void mr_buu_state_a1(hd_machine *m, uint16_t fighter);
void mr_buu_state_a4(hd_machine *m, uint16_t fighter);
void mr_buu_state_a6(hd_machine *m, uint16_t fighter);
void mr_buu_state_a8(hd_machine *m, uint16_t fighter);
void mr_buu_state_aa(hd_machine *m, uint16_t fighter);
void mr_buu_state_ac(hd_machine *m, uint16_t fighter);
void mr_buu_state_ad(hd_machine *m, uint16_t fighter);
void mr_buu_state_ae(hd_machine *m, uint16_t fighter);
void mr_buu_state_af(hd_machine *m, uint16_t fighter);
void mr_buu_state_b1(hd_machine *m, uint16_t fighter);
void mr_buu_state_c0(hd_machine *m, uint16_t fighter);
void mr_buu_state_c1(hd_machine *m, uint16_t fighter);
void mr_buu_state_c2(hd_machine *m, uint16_t fighter);
void mr_buu_state_c4(hd_machine *m, uint16_t fighter);
void mr_buu_state_ca(hd_machine *m, uint16_t fighter);
void mr_buu_state_d3(hd_machine *m, uint16_t fighter);
void piccolo_mr_buu_state_0a(hd_machine *m, uint16_t fighter);
void piccolo_state_3c(hd_machine *m, uint16_t fighter);
void piccolo_state_3e(hd_machine *m, uint16_t fighter);
void piccolo_state_82(hd_machine *m, uint16_t fighter);
void piccolo_state_93(hd_machine *m, uint16_t fighter);
void piccolo_state_9d(hd_machine *m, uint16_t fighter);
void piccolo_state_9e(hd_machine *m, uint16_t fighter);
void piccolo_state_a1(hd_machine *m, uint16_t fighter);
void piccolo_state_a2(hd_machine *m, uint16_t fighter);
void piccolo_state_a4(hd_machine *m, uint16_t fighter);
void piccolo_state_a5(hd_machine *m, uint16_t fighter);
void piccolo_state_a8(hd_machine *m, uint16_t fighter);
void piccolo_state_ab(hd_machine *m, uint16_t fighter);
void piccolo_state_ac(hd_machine *m, uint16_t fighter);
void piccolo_state_ad(hd_machine *m, uint16_t fighter);
void piccolo_state_ae(hd_machine *m, uint16_t fighter);
void piccolo_state_b1(hd_machine *m, uint16_t fighter);
void piccolo_state_b4(hd_machine *m, uint16_t fighter);
void piccolo_state_b5(hd_machine *m, uint16_t fighter);
void piccolo_state_b6(hd_machine *m, uint16_t fighter);
void piccolo_state_b7(hd_machine *m, uint16_t fighter);
void piccolo_state_b8(hd_machine *m, uint16_t fighter);
void piccolo_state_b9(hd_machine *m, uint16_t fighter);
void piccolo_state_ba(hd_machine *m, uint16_t fighter, uint16_t left_in_y);
void piccolo_state_bc(hd_machine *m, uint16_t fighter);
void piccolo_state_be(hd_machine *m, uint16_t fighter);
void piccolo_state_bf(hd_machine *m, uint16_t fighter);
void piccolo_state_c0(hd_machine *m, uint16_t fighter);
void piccolo_state_c1(hd_machine *m, uint16_t fighter);
void piccolo_state_c2(hd_machine *m, uint16_t fighter);
void piccolo_state_c3(hd_machine *m, uint16_t fighter);
void piccolo_state_cd(hd_machine *m, uint16_t fighter);
void piccolo_state_d0(hd_machine *m, uint16_t fighter);
void piccolo_state_d3(hd_machine *m, uint16_t fighter, uint16_t left_in_y);
void piccolo_state_d6(hd_machine *m, uint16_t fighter);
void piccolo_state_d8(hd_machine *m, uint16_t fighter);
void piccolo_state_d9(hd_machine *m, uint16_t fighter);
void shared_state_0c(hd_machine *m, uint16_t fighter);
void shared_state_a9(hd_machine *m, uint16_t fighter);
void shared_state_b2(hd_machine *m, uint16_t fighter);
void vegeta_mr_buu_state_c3(hd_machine *m, uint16_t fighter);
void vegeta_state_03(hd_machine *m, uint16_t fighter);
void vegeta_state_0c(hd_machine *m, uint16_t fighter);
void vegeta_state_3c(hd_machine *m, uint16_t fighter);
void vegeta_state_3e(hd_machine *m, uint16_t fighter);
void vegeta_state_82(hd_machine *m, uint16_t fighter);
void vegeta_state_93(hd_machine *m, uint16_t fighter);
void vegeta_state_95(hd_machine *m, uint16_t fighter);
void vegeta_state_9c(hd_machine *m, uint16_t fighter);
void vegeta_state_9d(hd_machine *m, uint16_t fighter);
void vegeta_state_9e(hd_machine *m, uint16_t fighter);
void vegeta_state_9f(hd_machine *m, uint16_t fighter);
void vegeta_state_a2(hd_machine *m, uint16_t fighter);
void vegeta_state_a4(hd_machine *m, uint16_t fighter);
void vegeta_state_a5(hd_machine *m, uint16_t fighter);
void vegeta_state_a6(hd_machine *m, uint16_t fighter);
void vegeta_state_a7(hd_machine *m, uint16_t fighter);
void vegeta_state_a9(hd_machine *m, uint16_t fighter);
void vegeta_state_ab(hd_machine *m, uint16_t fighter);
void vegeta_state_ac(hd_machine *m, uint16_t fighter);
void vegeta_state_ad(hd_machine *m, uint16_t fighter);
void vegeta_state_ae(hd_machine *m, uint16_t fighter);
void vegeta_state_af(hd_machine *m, uint16_t fighter);
void vegeta_state_b1(hd_machine *m, uint16_t fighter);
void vegeta_state_b2(hd_machine *m, uint16_t fighter);
void vegeta_state_b5(hd_machine *m, uint16_t fighter);
void vegeta_state_c0(hd_machine *m, uint16_t fighter);
void vegeta_state_c1(hd_machine *m, uint16_t fighter);
void vegeta_state_c2(hd_machine *m, uint16_t fighter);
void vegeta_state_c4(hd_machine *m, uint16_t fighter);
void vegeta_state_c8(hd_machine *m, uint16_t fighter);
void vegeta_state_c9(hd_machine *m, uint16_t fighter);
void vegeta_state_cb(hd_machine *m, uint16_t fighter);
void vegeta_state_cc(hd_machine *m, uint16_t fighter);
void vegeta_state_cd(hd_machine *m, uint16_t fighter);
void vegeta_state_d2(hd_machine *m, uint16_t fighter);
void vegeta_state_d6(hd_machine *m, uint16_t fighter);
void vegetto_state_0a(hd_machine *m, uint16_t fighter);
void vegetto_state_0c(hd_machine *m, uint16_t fighter);
void vegetto_state_3c(hd_machine *m, uint16_t fighter);
void vegetto_state_93(hd_machine *m, uint16_t fighter);
void vegetto_state_95(hd_machine *m, uint16_t fighter);
void vegetto_state_9d(hd_machine *m, uint16_t fighter);
void vegetto_state_a4(hd_machine *m, uint16_t fighter);
void vegetto_state_a5(hd_machine *m, uint16_t fighter);
void vegetto_state_a6(hd_machine *m, uint16_t fighter);
void vegetto_state_a7(hd_machine *m, uint16_t fighter);
void vegetto_state_a8(hd_machine *m, uint16_t fighter);
void vegetto_state_a9(hd_machine *m, uint16_t fighter);
void vegetto_state_aa(hd_machine *m, uint16_t fighter);
void vegetto_state_ae(hd_machine *m, uint16_t fighter);
void vegetto_state_af(hd_machine *m, uint16_t fighter);
void vegetto_state_b0(hd_machine *m, uint16_t fighter);
void vegetto_state_b1(hd_machine *m, uint16_t fighter);
void vegetto_state_c1(hd_machine *m, uint16_t fighter);
void vegetto_state_c2(hd_machine *m, uint16_t fighter);
void vegetto_state_c3(hd_machine *m, uint16_t fighter);
void vegetto_state_cb(hd_machine *m, uint16_t fighter);
void vegetto_state_cc(hd_machine *m, uint16_t fighter);
void vegetto_state_cd(hd_machine *m, uint16_t fighter);
void vegetto_state_ce(hd_machine *m, uint16_t fighter);
void vegetto_state_cf(hd_machine *m, uint16_t fighter);
void vegetto_state_d0(hd_machine *m, uint16_t fighter);
void vegetto_state_d1(hd_machine *m, uint16_t fighter);
void vegetto_state_d4(hd_machine *m, uint16_t fighter);
void vegetto_state_d5(hd_machine *m, uint16_t fighter);

#endif
