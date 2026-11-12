/*
 * ps2_hw.h - single source of truth for PS2 (EE-side) hardware addresses and register bit fields.
 *
 * GENERATED CONTENT, HAND-REVIEWED. Rules for this file:
 *   - Every constant carries a trailing citation: a ps2tek section + quoted text from that section,
 *     AND a ps2sdk and/or PCSX2 file:line (paths relative to ref_src/ps2sdk and ref_src/pcsx2).
 *     Nothing here is guessed. tools/check_hw_addresses.py re-verifies every citation against
 *     ref_src on each run and fails if a cited line does not carry the value / field name.
 *   - All constants are uint32_t in both C and C++ (guest addresses are 32-bit regardless of the
 *     host pointer width; never store them in a host pointer-sized integer).
 *   - PS2_HW_ADDR  = a guest address (register, FIFO, or memory-window base).
 *     PS2_HW_BITS  = a bit mask, field value, size, offset or cause number (not an address).
 *   - Known source disagreements are recorded in docs/audit/hw_addresses.md.
 *   - Compile with -DPS2_HW_SELFTEST to enable the static self-consistency asserts at the bottom.
 *
 * Not included anywhere yet on purpose; see docs/audit/hw_addresses.md for the migration list.
 */
#ifndef GT4_HAL_PS2_HW_H
#define GT4_HAL_PS2_HW_H

#include <stdint.h>

#ifdef __cplusplus
#define PS2_HW_ADDR(name, value) static constexpr uint32_t name = UINT32_C(value)
#define PS2_HW_BITS(name, value) static constexpr uint32_t name = UINT32_C(value)
#else
/* C: an enum with a fixed uint32_t underlying type gives a true integer constant expression of
 * type uint32_t (usable in case labels and static initialisers). C23 feature, accepted by the
 * project's clang in every C mode as an extension. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
#pragma clang diagnostic ignored "-Wpedantic"
#endif
#define PS2_HW_ADDR(name, value) enum : uint32_t { name = UINT32_C(value) }
#define PS2_HW_BITS(name, value) enum : uint32_t { name = UINT32_C(value) }
#endif

/* ---- Memory map: windows and segment bases ---- */
PS2_HW_ADDR(PS2_EE_IO_BASE, 0x10000000); /* ps2tek: Memory Map "10000000h 10000000h 64 KB I/O registers"; pcsx2: pcsx2/Memory.cpp:438; pcsx2: pcsx2/Hw.h:10 */
PS2_HW_BITS(PS2_EE_IO_SIZE, 0x00010000); /* ps2tek: Memory Map "10000000h 10000000h 64 KB I/O registers"; pcsx2: pcsx2/MemoryTypes.h:15 */
PS2_HW_ADDR(PS2_VU0_CODE_BASE, 0x11000000); /* ps2tek: Memory Map "11000000h 11000000h 4 KB VU0 code memory"; pcsx2: pcsx2/Memory.cpp:393; ps2sdk: common/include/vif_registers.h:11 */
PS2_HW_BITS(PS2_VU0_CODE_SIZE, 0x00001000); /* ps2tek: Memory Map "11000000h 11000000h 4 KB VU0 code memory"; pcsx2: pcsx2/VUmicro.h:11 */
PS2_HW_ADDR(PS2_VU0_DATA_BASE, 0x11004000); /* ps2tek: Memory Map "11004000h 11004000h 4 KB VU0 data memory"; pcsx2: pcsx2/Memory.cpp:398; ps2sdk: common/include/vif_registers.h:12 */
PS2_HW_BITS(PS2_VU0_DATA_SIZE, 0x00001000); /* ps2tek: Memory Map "11004000h 11004000h 4 KB VU0 data memory"; pcsx2: pcsx2/VUmicro.h:10 */
PS2_HW_ADDR(PS2_VU1_CODE_BASE, 0x11008000); /* ps2tek: Memory Map "11008000h 11008000h 16 KB VU1 code memory"; pcsx2: pcsx2/Memory.cpp:394; ps2sdk: common/include/vif_registers.h:14 */
PS2_HW_BITS(PS2_VU1_CODE_SIZE, 0x00004000); /* ps2tek: Memory Map "11008000h 11008000h 16 KB VU1 code memory"; pcsx2: pcsx2/VUmicro.h:13 */
PS2_HW_ADDR(PS2_VU1_DATA_BASE, 0x1100C000); /* ps2tek: Memory Map "1100C000h 1100C000h 16 KB VU1 data memory"; pcsx2: pcsx2/Memory.cpp:402; ps2sdk: common/include/vif_registers.h:15 */
PS2_HW_BITS(PS2_VU1_DATA_SIZE, 0x00004000); /* ps2tek: Memory Map "1100C000h 1100C000h 16 KB VU1 data memory"; pcsx2: pcsx2/VUmicro.h:12 */
PS2_HW_ADDR(PS2_GS_PRIV_BASE, 0x12000000); /* ps2tek: Memory Map "12000000h 12000000h 8 KB GS privileged registers"; pcsx2: pcsx2/Memory.cpp:440 */
PS2_HW_BITS(PS2_GS_PRIV_SIZE, 0x00002000); /* ps2tek: Memory Map "12000000h 12000000h 8 KB GS privileged registers"; pcsx2: pcsx2/MemoryTypes.h:23 */
PS2_HW_ADDR(PS2_SCRATCHPAD_BASE, 0x70000000); /* ps2tek: Memory Map "70000000h --------- 16 KB Scratchpad RAM"; ps2sdk: ee/packet/src/packet.c:6; pcsx2: pcsx2/Memory.cpp:16 */
PS2_HW_BITS(PS2_SCRATCHPAD_SIZE, 0x00004000); /* ps2tek: Memory Map "70000000h --------- 16 KB Scratchpad RAM"; ps2sdk: ee/libgs/src/dma.c:84; pcsx2: pcsx2/MemoryTypes.h:16 */
PS2_HW_ADDR(PS2_EE_UNCACHED_BASE, 0x20000000); /* ps2tek: Memory Map "20000000h 00000000h 32 MB Main RAM, uncached"; ps2sdk: ee/kernel/include/kernel.h:37 */
PS2_HW_ADDR(PS2_EE_UNCACHED_ACCEL_BASE, 0x30000000); /* ps2tek: Memory Map "30100000h 00100000h 31 MB Main RAM, uncached and accelerated"; ps2sdk: ee/kernel/include/kernel.h:43 */
PS2_HW_ADDR(PS2_KSEG0_BASE, 0x80000000); /* ps2tek: Memory Map "KSEG0: 80000000h-9FFFFFFFh Kernel segment 0"; pcsx2: pcsx2/Memory.cpp:458 */
PS2_HW_ADDR(PS2_KSEG1_BASE, 0xA0000000); /* ps2tek: Memory Map "KSEG1: A0000000h-BFFFFFFFh Kernel segment 1"; pcsx2: pcsx2/Memory.cpp:460 */
PS2_HW_ADDR(PS2_IOP_IO_BASE, 0x1F800000); /* ps2tek: Memory Map "1F800000h 64 KB Various I/O registers"; pcsx2: pcsx2/Memory.cpp:431 */
/* KSEG1 (uncached kernel) alias of a physical address, e.g. PS2_KSEG1(PS2_T2_COUNT) == 0xB0001000. ps2tek: Memory Map "KSEG1: A0000000h-BFFFFFFFh Kernel segment 1"; ps2sdk: ee/kernel/include/timer.h:43 */
#define PS2_KSEG1(phys) ((uint32_t)((uint32_t)(phys) | PS2_KSEG1_BASE))
/* Physical address of any KUSEG/KSEG0/KSEG1 alias (strip the top three bits). pcsx2: pcsx2/Memory.cpp:460 */
#define PS2_PHYS(addr) ((uint32_t)((uint32_t)(addr) & UINT32_C(0x1FFFFFFF)))

/* ---- EE Timers ---- */
PS2_HW_ADDR(PS2_T0_COUNT, 0x10000000); /* ps2tek: EE Timers "10000000h + N*800h TN_COUNT"; ps2sdk: common/include/ee_regs.h:14; pcsx2: pcsx2/Hw.h:90 */
PS2_HW_ADDR(PS2_T0_MODE, 0x10000010); /* ps2tek: EE Timers "10000010h + N*800h TN_MODE"; ps2sdk: common/include/ee_regs.h:15; pcsx2: pcsx2/Hw.h:91 */
PS2_HW_ADDR(PS2_T0_COMP, 0x10000020); /* ps2tek: EE Timers "10000020h + N*800h TN_COMP"; ps2sdk: common/include/ee_regs.h:16; pcsx2: pcsx2/Hw.h:92 */
PS2_HW_ADDR(PS2_T0_HOLD, 0x10000030); /* ps2tek: EE Timers "10000030h + N*800h TN_HOLD"; ps2sdk: common/include/ee_regs.h:17; pcsx2: pcsx2/Hw.h:93 */
PS2_HW_ADDR(PS2_T1_COUNT, 0x10000800); /* ps2tek: EE Timers "10000000h + N*800h TN_COUNT"; ps2sdk: common/include/ee_regs.h:18; pcsx2: pcsx2/Hw.h:95 */
PS2_HW_ADDR(PS2_T1_MODE, 0x10000810); /* ps2tek: EE Timers "10000010h + N*800h TN_MODE"; ps2sdk: common/include/ee_regs.h:19; pcsx2: pcsx2/Hw.h:96 */
PS2_HW_ADDR(PS2_T1_COMP, 0x10000820); /* ps2tek: EE Timers "10000020h + N*800h TN_COMP"; ps2sdk: common/include/ee_regs.h:20; pcsx2: pcsx2/Hw.h:97 */
PS2_HW_ADDR(PS2_T1_HOLD, 0x10000830); /* ps2tek: EE Timers "10000030h + N*800h TN_HOLD"; ps2sdk: common/include/ee_regs.h:21; pcsx2: pcsx2/Hw.h:98 */
PS2_HW_ADDR(PS2_T2_COUNT, 0x10001000); /* ps2tek: EE Timers "10000000h + N*800h TN_COUNT"; ps2sdk: common/include/ee_regs.h:22; pcsx2: pcsx2/Hw.h:100 */
PS2_HW_ADDR(PS2_T2_MODE, 0x10001010); /* ps2tek: EE Timers "10000010h + N*800h TN_MODE"; ps2sdk: common/include/ee_regs.h:23; pcsx2: pcsx2/Hw.h:101 */
PS2_HW_ADDR(PS2_T2_COMP, 0x10001020); /* ps2tek: EE Timers "10000020h + N*800h TN_COMP"; ps2sdk: common/include/ee_regs.h:24; pcsx2: pcsx2/Hw.h:102 */
PS2_HW_ADDR(PS2_T3_COUNT, 0x10001800); /* ps2tek: EE Timers "10000000h + N*800h TN_COUNT"; ps2sdk: common/include/ee_regs.h:25; pcsx2: pcsx2/Hw.h:104 */
PS2_HW_ADDR(PS2_T3_MODE, 0x10001810); /* ps2tek: EE Timers "10000010h + N*800h TN_MODE"; ps2sdk: common/include/ee_regs.h:26; pcsx2: pcsx2/Hw.h:105 */
PS2_HW_ADDR(PS2_T3_COMP, 0x10001820); /* ps2tek: EE Timers "10000020h + N*800h TN_COMP"; ps2sdk: common/include/ee_regs.h:27; pcsx2: pcsx2/Hw.h:106 */
PS2_HW_BITS(PS2_TIMER_STRIDE, 0x00000800); /* ps2tek: EE Timers "10000000h + N*800h TN_COUNT"; pcsx2: pcsx2/Hw.h:12 */
PS2_HW_BITS(PS2_T_MODE_CLKS, 0x00000003); /* ps2tek: EE Timers "0-1 Clock"; ps2sdk: ee/kernel/include/timer.h:48; pcsx2: pcsx2/Counters.h:14 */
PS2_HW_BITS(PS2_T_MODE_GATE, 0x00000004); /* ps2tek: EE Timers "2 Gate enable"; ps2sdk: ee/kernel/include/timer.h:48; pcsx2: pcsx2/Counters.h:18 */
PS2_HW_BITS(PS2_T_MODE_GATS, 0x00000008); /* ps2tek: EE Timers "3 Gate type"; ps2sdk: ee/kernel/include/timer.h:49; pcsx2: pcsx2/Counters.h:22 */
PS2_HW_BITS(PS2_T_MODE_GATM, 0x00000030); /* ps2tek: EE Timers "4-5 Gate mode"; ps2sdk: ee/kernel/include/timer.h:49; pcsx2: pcsx2/Counters.h:28 */
PS2_HW_BITS(PS2_T_MODE_ZRET, 0x00000040); /* ps2tek: EE Timers "6 Clear counter when it reaches compare value"; ps2sdk: ee/kernel/include/timer.h:50; pcsx2: pcsx2/Counters.h:32 */
PS2_HW_BITS(PS2_T_MODE_CUE, 0x00000080); /* ps2tek: EE Timers "7 Timer enable"; ps2sdk: ee/kernel/include/timer.h:50; pcsx2: pcsx2/Counters.h:36 */
PS2_HW_BITS(PS2_T_MODE_CMPE, 0x00000100); /* ps2tek: EE Timers "8 Compare interrupt enable"; ps2sdk: ee/kernel/include/timer.h:51; pcsx2: pcsx2/Counters.h:39 */
PS2_HW_BITS(PS2_T_MODE_OVFE, 0x00000200); /* ps2tek: EE Timers "9 Overflow interrupt enable"; ps2sdk: ee/kernel/include/timer.h:51; pcsx2: pcsx2/Counters.h:42 */
PS2_HW_BITS(PS2_T_MODE_EQUF, 0x00000400); /* ps2tek: EE Timers "10 Compare interrupt flag"; ps2sdk: ee/kernel/include/timer.h:52; pcsx2: pcsx2/Counters.h:46 */
PS2_HW_BITS(PS2_T_MODE_OVFF, 0x00000800); /* ps2tek: EE Timers "11 Overflow interrupt flag"; ps2sdk: ee/kernel/include/timer.h:52; pcsx2: pcsx2/Counters.h:50 */

/* ---- Image Processing Unit (IPU) ---- */
PS2_HW_ADDR(PS2_IPU_CMD, 0x10002000); /* ps2tek: IPU I/O Registers "10002000h IPU_CMD - IPU Send Command"; ps2sdk: common/include/ee_regs.h:28; pcsx2: pcsx2/Hw.h:108 */
PS2_HW_ADDR(PS2_IPU_CTRL, 0x10002010); /* ps2tek: IPU I/O Registers "10002010h IPU_CTRL - IPU Control/Status"; ps2sdk: common/include/ee_regs.h:29; pcsx2: pcsx2/Hw.h:109 */
PS2_HW_ADDR(PS2_IPU_BP, 0x10002020); /* ps2tek: IPU I/O Registers "10002020h IPU_BP - Bitstream Position"; ps2sdk: common/include/ee_regs.h:30; pcsx2: pcsx2/Hw.h:110 */
PS2_HW_ADDR(PS2_IPU_TOP, 0x10002030); /* ps2tek: I/O Maps "10002030h 8h Top of bitstream"; ps2sdk: common/include/ee_regs.h:31; pcsx2: pcsx2/Hw.h:111 */
PS2_HW_ADDR(PS2_IPU_OUT_FIFO, 0x10007000); /* ps2tek: I/O Maps "10007000h 10h Out FIFO (read)"; ps2sdk: common/include/ee_regs.h:87; pcsx2: pcsx2/Hw.h:174 */
PS2_HW_ADDR(PS2_IPU_IN_FIFO, 0x10007010); /* ps2tek: I/O Maps "10007010h 10h In FIFO (write)"; ps2sdk: common/include/ee_regs.h:88; pcsx2: pcsx2/Hw.h:175 */
PS2_HW_BITS(PS2_IPU_CTRL_IFC, 0x0000000F); /* ps2tek: IPU I/O Registers "0-3 IFC - Size of data in input FIFO in quadwords"; pcsx2: pcsx2/IPU/IPU.h:37 */
PS2_HW_BITS(PS2_IPU_CTRL_OFC, 0x000000F0); /* ps2tek: IPU I/O Registers "4-7 OFC - Size of data in output FIFO in quadwords"; pcsx2: pcsx2/IPU/IPU.h:38 */
PS2_HW_BITS(PS2_IPU_CTRL_CBP, 0x00003F00); /* ps2tek: IPU I/O Registers "8-13 CBP - Coded block pattern"; pcsx2: pcsx2/IPU/IPU.h:39 */
PS2_HW_BITS(PS2_IPU_CTRL_ECD, 0x00004000); /* ps2tek: IPU I/O Registers "14 ECD - Error code detected"; pcsx2: pcsx2/IPU/IPU.h:40 */
PS2_HW_BITS(PS2_IPU_CTRL_SCD, 0x00008000); /* ps2tek: IPU I/O Registers "15 SCD - Start code detected"; pcsx2: pcsx2/IPU/IPU.h:41 */
PS2_HW_BITS(PS2_IPU_CTRL_IDP, 0x00030000); /* ps2tek: IPU I/O Registers "16-17 IDP - Intra DC precision"; pcsx2: pcsx2/IPU/IPU.h:42 */
PS2_HW_BITS(PS2_IPU_CTRL_AS, 0x00100000); /* ps2tek: IPU I/O Registers "20 AS - Scan pattern for BDEC"; pcsx2: pcsx2/IPU/IPU.h:44 */
PS2_HW_BITS(PS2_IPU_CTRL_IVF, 0x00200000); /* ps2tek: IPU I/O Registers "21 IVF - Intra VLC format"; pcsx2: pcsx2/IPU/IPU.h:45 */
PS2_HW_BITS(PS2_IPU_CTRL_QST, 0x00400000); /* ps2tek: IPU I/O Registers "22 QST - Quantize step for BDEC"; pcsx2: pcsx2/IPU/IPU.h:46 */
PS2_HW_BITS(PS2_IPU_CTRL_MP1, 0x00800000); /* ps2tek: IPU I/O Registers "23 MP1 - If set, treats bitstream as MPEG1"; pcsx2: pcsx2/IPU/IPU.h:47 */
PS2_HW_BITS(PS2_IPU_CTRL_PCT, 0x07000000); /* ps2tek: IPU I/O Registers "24-26 Picture type for VDEC"; pcsx2: pcsx2/IPU/IPU.h:48 */
PS2_HW_BITS(PS2_IPU_CTRL_RST, 0x40000000); /* ps2tek: IPU I/O Registers "30 RST - Writing 1 to this resets the whole IPU"; pcsx2: pcsx2/IPU/IPU.h:50 */
PS2_HW_BITS(PS2_IPU_CTRL_BUSY, 0x80000000); /* ps2tek: IPU I/O Registers "31 Busy"; pcsx2: pcsx2/IPU/IPU.h:51 */
PS2_HW_BITS(PS2_IPU_BP_BP, 0x0000007F); /* ps2tek: IPU I/O Registers "0-6 BP - Position within the 128-bit quadword being decoded in bits"; pcsx2: pcsx2/IPU/IPU.cpp:251 */
PS2_HW_BITS(PS2_IPU_BP_IFC, 0x00000F00); /* ps2tek: IPU I/O Registers "8-11 IFC - Size of data in input FIFO in quadwords"; pcsx2: pcsx2/IPU/IPU.cpp:252 */
PS2_HW_BITS(PS2_IPU_BP_FP, 0x00030000); /* ps2tek: IPU I/O Registers "16-17 FP - Size of data in internal buffer in quadwords"; pcsx2: pcsx2/IPU/IPU.cpp:253 */

/* ---- Graphics Interface (GIF) ---- */
PS2_HW_ADDR(PS2_GIF_CTRL, 0x10003000); /* ps2tek: GIF I/O "10003000h GIF_CTRL - Control register (W)"; ps2sdk: common/include/ee_regs.h:32; pcsx2: pcsx2/Hw.h:113 */
PS2_HW_ADDR(PS2_GIF_MODE, 0x10003010); /* ps2tek: GIF I/O "10003010h GIF_MODE - Mode of operation (W)"; ps2sdk: common/include/ee_regs.h:33; pcsx2: pcsx2/Hw.h:114 */
PS2_HW_ADDR(PS2_GIF_STAT, 0x10003020); /* ps2tek: GIF I/O "10003020h GIF_STAT - Status register (R)"; ps2sdk: common/include/ee_regs.h:34; pcsx2: pcsx2/Hw.h:115 */
PS2_HW_ADDR(PS2_GIF_TAG0, 0x10003040); /* ps2tek: GIF I/O "10003040h GIF_TAG0 (R)"; ps2sdk: common/include/ee_regs.h:35; pcsx2: pcsx2/Hw.h:116 */
PS2_HW_ADDR(PS2_GIF_TAG1, 0x10003050); /* ps2tek: GIF I/O "10003050h GIF_TAG1 (R)"; ps2sdk: common/include/ee_regs.h:36; pcsx2: pcsx2/Hw.h:117 */
PS2_HW_ADDR(PS2_GIF_TAG2, 0x10003060); /* ps2tek: GIF I/O "10003060h GIF_TAG2 (R)"; ps2sdk: common/include/ee_regs.h:37; pcsx2: pcsx2/Hw.h:118 */
PS2_HW_ADDR(PS2_GIF_TAG3, 0x10003070); /* ps2tek: GIF I/O "10003070h GIF_TAG3 (R)"; ps2sdk: common/include/ee_regs.h:38; pcsx2: pcsx2/Hw.h:119 */
PS2_HW_ADDR(PS2_GIF_CNT, 0x10003080); /* ps2tek: GIF I/O "10003080h GIF_CNT (R)"; ps2sdk: common/include/ee_regs.h:39; pcsx2: pcsx2/Hw.h:120 */
PS2_HW_ADDR(PS2_GIF_P3CNT, 0x10003090); /* ps2tek: GIF I/O "10003090h GIF_P3CNT (R)"; ps2sdk: common/include/ee_regs.h:40; pcsx2: pcsx2/Hw.h:121 */
PS2_HW_ADDR(PS2_GIF_P3TAG, 0x100030A0); /* ps2tek: GIF I/O "100030A0h GIF_P3TAG (R)"; ps2sdk: common/include/ee_regs.h:41; pcsx2: pcsx2/Hw.h:122 */
PS2_HW_ADDR(PS2_GIF_FIFO, 0x10006000); /* ps2tek: I/O Maps "10006000h 10h GIF FIFO"; ps2sdk: common/include/ee_regs.h:86; pcsx2: pcsx2/Hw.h:172 */
PS2_HW_BITS(PS2_GIF_CTRL_RST, 0x00000001); /* ps2tek: GIF I/O "0 Reset GIF"; pcsx2: pcsx2/Gif.h:88 */
PS2_HW_BITS(PS2_GIF_CTRL_PSE, 0x00000008); /* ps2tek: GIF I/O "3 Temporary stop (1=stop transfers, 0=restart transfers)"; pcsx2: pcsx2/Gif.h:90 */
PS2_HW_BITS(PS2_GIF_MODE_M3R, 0x00000001); /* ps2tek: GIF I/O "0 Mask PATH3 (1=Mask)"; pcsx2: pcsx2/Gif.h:108 */
PS2_HW_BITS(PS2_GIF_MODE_IMT, 0x00000004); /* ps2tek: GIF I/O "2 Intermittent mode"; pcsx2: pcsx2/Gif.h:110 */
PS2_HW_BITS(PS2_GIF_STAT_M3R, 0x00000001); /* ps2tek: GIF I/O "0 PATH3 masked by GIF_MODE"; pcsx2: pcsx2/Gif.h:128 */
PS2_HW_BITS(PS2_GIF_STAT_M3P, 0x00000002); /* ps2tek: GIF I/O "1 PATH3 masked by VIF1 MASKP3 register"; pcsx2: pcsx2/Gif.h:129 */
PS2_HW_BITS(PS2_GIF_STAT_IMT, 0x00000004); /* ps2tek: GIF I/O "2 Intermittent mode activated"; pcsx2: pcsx2/Gif.h:130 */
PS2_HW_BITS(PS2_GIF_STAT_PSE, 0x00000008); /* ps2tek: GIF I/O "3 Temporary stop"; pcsx2: pcsx2/Gif.h:131 */
PS2_HW_BITS(PS2_GIF_STAT_IP3, 0x00000020); /* ps2tek: GIF I/O "5 PATH3 interrupted"; pcsx2: pcsx2/Gif.h:133 */
PS2_HW_BITS(PS2_GIF_STAT_P3Q, 0x00000040); /* ps2tek: GIF I/O "6 PATH3 queued"; pcsx2: pcsx2/Gif.h:134 */
PS2_HW_BITS(PS2_GIF_STAT_P2Q, 0x00000080); /* ps2tek: GIF I/O "7 PATH2 queued"; pcsx2: pcsx2/Gif.h:135 */
PS2_HW_BITS(PS2_GIF_STAT_P1Q, 0x00000100); /* ps2tek: GIF I/O "8 PATH1 queued"; pcsx2: pcsx2/Gif.h:136 */
PS2_HW_BITS(PS2_GIF_STAT_OPH, 0x00000200); /* ps2tek: GIF I/O "9 Output path (1=transfer ongoing)"; pcsx2: pcsx2/Gif.h:137 */
PS2_HW_BITS(PS2_GIF_STAT_APATH, 0x00000C00); /* ps2tek: GIF I/O "10-11 Active path"; pcsx2: pcsx2/Gif.h:138 */
PS2_HW_BITS(PS2_GIF_STAT_DIR, 0x00001000); /* ps2tek: GIF I/O "12 Transfer direction (0=EE->GS, 1=GS->EE)"; pcsx2: pcsx2/Gif.h:139 */
PS2_HW_BITS(PS2_GIF_STAT_FQC, 0x1F000000); /* ps2tek: GIF I/O "24-28 Data in GIF FIFO (in quadwords, max 16)"; pcsx2: pcsx2/Gif.h:141 */
PS2_HW_BITS(PS2_GIF_STAT_APATH_SHIFT, 10); /* ps2tek: GIF I/O "10-11 Active path"; pcsx2: pcsx2/Gif.h:138 */
PS2_HW_BITS(PS2_GIF_STAT_FQC_SHIFT, 24); /* ps2tek: GIF I/O "24-28 Data in GIF FIFO (in quadwords, max 16)"; pcsx2: pcsx2/Gif.h:141 */

/* ---- Vector Interface (VIF0 / VIF1) ---- */
PS2_HW_ADDR(PS2_VIF0_STAT, 0x10003800); /* ps2tek: VIF I/O Registers "10003800h/10003C00h VIFn_STAT"; ps2sdk: common/include/ee_regs.h:42; pcsx2: pcsx2/Hw.h:125 */
PS2_HW_ADDR(PS2_VIF0_FBRST, 0x10003810); /* ps2tek: VIF I/O Registers "10003810h/10003C10h VIFn_FBRST"; ps2sdk: common/include/ee_regs.h:43; pcsx2: pcsx2/Hw.h:126 */
PS2_HW_ADDR(PS2_VIF0_ERR, 0x10003820); /* ps2tek: VIF I/O Registers "10003820h/10003C20h VIFn_ERR"; ps2sdk: common/include/ee_regs.h:44; pcsx2: pcsx2/Hw.h:127 */
PS2_HW_ADDR(PS2_VIF0_MARK, 0x10003830); /* ps2tek: VIF I/O Registers "10003830h/10003C30h VIFn_MARK"; ps2sdk: common/include/ee_regs.h:45; pcsx2: pcsx2/Hw.h:128 */
PS2_HW_ADDR(PS2_VIF0_CYCLE, 0x10003840); /* ps2tek: VIF I/O Registers "10003840h/10003C40h VIFn_CYCLE"; ps2sdk: common/include/ee_regs.h:46; pcsx2: pcsx2/Hw.h:129 */
PS2_HW_ADDR(PS2_VIF0_MODE, 0x10003850); /* ps2tek: VIF I/O Registers "10003850h/10003C50h VIFn_MODE"; ps2sdk: common/include/ee_regs.h:47; pcsx2: pcsx2/Hw.h:130 */
PS2_HW_ADDR(PS2_VIF0_NUM, 0x10003860); /* ps2tek: VIF I/O Registers "10003860h/10003C60h VIFn_NUM"; ps2sdk: common/include/ee_regs.h:48; pcsx2: pcsx2/Hw.h:131 */
PS2_HW_ADDR(PS2_VIF0_MASK, 0x10003870); /* ps2tek: VIF I/O Registers "10003870h/10003C70h VIFn_MASK"; ps2sdk: common/include/ee_regs.h:49; pcsx2: pcsx2/Hw.h:132 */
PS2_HW_ADDR(PS2_VIF0_CODE, 0x10003880); /* ps2tek: VIF I/O Registers "10003880h/10003C80h VIFn_CODE"; ps2sdk: common/include/ee_regs.h:50; pcsx2: pcsx2/Hw.h:133 */
PS2_HW_ADDR(PS2_VIF0_ITOPS, 0x10003890); /* ps2tek: VIF I/O Registers "10003890h/10003C90h VIFn_ITOPS"; ps2sdk: common/include/ee_regs.h:51; pcsx2: pcsx2/Hw.h:134 */
PS2_HW_ADDR(PS2_VIF0_ITOP, 0x100038D0); /* ps2tek: VIF I/O Registers "100038D0h/10003CD0h VIFn_ITOP"; ps2sdk: common/include/ee_regs.h:52; pcsx2: pcsx2/Hw.h:135 */
PS2_HW_ADDR(PS2_VIF0_R0, 0x10003900); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:53; pcsx2: pcsx2/Hw.h:137 */
PS2_HW_ADDR(PS2_VIF0_R1, 0x10003910); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:54; pcsx2: pcsx2/Hw.h:138 */
PS2_HW_ADDR(PS2_VIF0_R2, 0x10003920); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:55; pcsx2: pcsx2/Hw.h:139 */
PS2_HW_ADDR(PS2_VIF0_R3, 0x10003930); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:56; pcsx2: pcsx2/Hw.h:140 */
PS2_HW_ADDR(PS2_VIF0_C0, 0x10003940); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:57; pcsx2: pcsx2/Hw.h:141 */
PS2_HW_ADDR(PS2_VIF0_C1, 0x10003950); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:58; pcsx2: pcsx2/Hw.h:142 */
PS2_HW_ADDR(PS2_VIF0_C2, 0x10003960); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:59; pcsx2: pcsx2/Hw.h:143 */
PS2_HW_ADDR(PS2_VIF0_C3, 0x10003970); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:60; pcsx2: pcsx2/Hw.h:144 */
PS2_HW_ADDR(PS2_VIF1_STAT, 0x10003C00); /* ps2tek: VIF I/O Registers "10003800h/10003C00h VIFn_STAT"; ps2sdk: common/include/ee_regs.h:61; pcsx2: pcsx2/Hw.h:146 */
PS2_HW_ADDR(PS2_VIF1_FBRST, 0x10003C10); /* ps2tek: VIF I/O Registers "10003810h/10003C10h VIFn_FBRST"; ps2sdk: common/include/ee_regs.h:62; pcsx2: pcsx2/Hw.h:147 */
PS2_HW_ADDR(PS2_VIF1_ERR, 0x10003C20); /* ps2tek: VIF I/O Registers "10003820h/10003C20h VIFn_ERR"; ps2sdk: common/include/ee_regs.h:63; pcsx2: pcsx2/Hw.h:148 */
PS2_HW_ADDR(PS2_VIF1_MARK, 0x10003C30); /* ps2tek: VIF I/O Registers "10003830h/10003C30h VIFn_MARK"; ps2sdk: common/include/ee_regs.h:64; pcsx2: pcsx2/Hw.h:149 */
PS2_HW_ADDR(PS2_VIF1_CYCLE, 0x10003C40); /* ps2tek: VIF I/O Registers "10003840h/10003C40h VIFn_CYCLE"; ps2sdk: common/include/ee_regs.h:65; pcsx2: pcsx2/Hw.h:150 */
PS2_HW_ADDR(PS2_VIF1_MODE, 0x10003C50); /* ps2tek: VIF I/O Registers "10003850h/10003C50h VIFn_MODE"; ps2sdk: common/include/ee_regs.h:66; pcsx2: pcsx2/Hw.h:151 */
PS2_HW_ADDR(PS2_VIF1_NUM, 0x10003C60); /* ps2tek: VIF I/O Registers "10003860h/10003C60h VIFn_NUM"; ps2sdk: common/include/ee_regs.h:67; pcsx2: pcsx2/Hw.h:152 */
PS2_HW_ADDR(PS2_VIF1_MASK, 0x10003C70); /* ps2tek: VIF I/O Registers "10003870h/10003C70h VIFn_MASK"; ps2sdk: common/include/ee_regs.h:68; pcsx2: pcsx2/Hw.h:153 */
PS2_HW_ADDR(PS2_VIF1_CODE, 0x10003C80); /* ps2tek: VIF I/O Registers "10003880h/10003C80h VIFn_CODE"; ps2sdk: common/include/ee_regs.h:69; pcsx2: pcsx2/Hw.h:154 */
PS2_HW_ADDR(PS2_VIF1_ITOPS, 0x10003C90); /* ps2tek: VIF I/O Registers "10003890h/10003C90h VIFn_ITOPS"; ps2sdk: common/include/ee_regs.h:70; pcsx2: pcsx2/Hw.h:155 */
PS2_HW_ADDR(PS2_VIF1_BASE, 0x10003CA0); /* ps2tek: VIF I/O Registers "10003CA0h VIF1_BASE"; ps2sdk: common/include/ee_regs.h:71; pcsx2: pcsx2/Hw.h:156 */
PS2_HW_ADDR(PS2_VIF1_OFST, 0x10003CB0); /* ps2tek: VIF I/O Registers "10003CB0h VIF1_OFST"; ps2sdk: common/include/ee_regs.h:72; pcsx2: pcsx2/Hw.h:157 */
PS2_HW_ADDR(PS2_VIF1_TOPS, 0x10003CC0); /* ps2tek: VIF I/O Registers "10003CC0h VIF1_TOPS"; ps2sdk: common/include/ee_regs.h:73; pcsx2: pcsx2/Hw.h:158 */
PS2_HW_ADDR(PS2_VIF1_ITOP, 0x10003CD0); /* ps2tek: VIF I/O Registers "100038D0h/10003CD0h VIFn_ITOP"; ps2sdk: common/include/ee_regs.h:74; pcsx2: pcsx2/Hw.h:159 */
PS2_HW_ADDR(PS2_VIF1_TOP, 0x10003CE0); /* ps2tek: VIF I/O Registers "10003CE0h VIF1_TOP"; ps2sdk: common/include/ee_regs.h:75; pcsx2: pcsx2/Hw.h:160 */
PS2_HW_ADDR(PS2_VIF1_R0, 0x10003D00); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:76; pcsx2: pcsx2/Hw.h:161 */
PS2_HW_ADDR(PS2_VIF1_R1, 0x10003D10); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:77; pcsx2: pcsx2/Hw.h:162 */
PS2_HW_ADDR(PS2_VIF1_R2, 0x10003D20); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:78; pcsx2: pcsx2/Hw.h:163 */
PS2_HW_ADDR(PS2_VIF1_R3, 0x10003D30); /* ps2tek: VIF I/O Registers "10003900h-10003930h/10003D00h-10003D30 VIFn_RN"; ps2sdk: common/include/ee_regs.h:79; pcsx2: pcsx2/Hw.h:164 */
PS2_HW_ADDR(PS2_VIF1_C0, 0x10003D40); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:80; pcsx2: pcsx2/Hw.h:165 */
PS2_HW_ADDR(PS2_VIF1_C1, 0x10003D50); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:81; pcsx2: pcsx2/Hw.h:166 */
PS2_HW_ADDR(PS2_VIF1_C2, 0x10003D60); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:82; pcsx2: pcsx2/Hw.h:167 */
PS2_HW_ADDR(PS2_VIF1_C3, 0x10003D70); /* ps2tek: VIF I/O Registers "10003940h-10003970h/10003D40h-10003D70 VIFn_CN"; ps2sdk: common/include/ee_regs.h:83; pcsx2: pcsx2/Hw.h:168 */
PS2_HW_ADDR(PS2_VIF0_FIFO, 0x10004000); /* ps2tek: VIF I/O Registers "24-28 FQC - Amount of quadwords in FIFO"; ps2sdk: common/include/ee_regs.h:84; pcsx2: pcsx2/Hw.h:170 */
PS2_HW_ADDR(PS2_VIF1_FIFO, 0x10005000); /* ps2tek: VIF I/O Registers "24-28 FQC - Amount of quadwords in FIFO"; ps2sdk: common/include/ee_regs.h:85; pcsx2: pcsx2/Hw.h:171 */
PS2_HW_BITS(PS2_VIF_STAT_VPS, 0x00000003); /* ps2tek: VIF I/O Registers "0-1 VPS - VIF command status"; pcsx2: pcsx2/Vif.h:34 */
PS2_HW_BITS(PS2_VIF_STAT_VEW, 0x00000004); /* ps2tek: VIF I/O Registers "2 VEW - VU is executing microprogram"; pcsx2: pcsx2/Vif.h:35 */
PS2_HW_BITS(PS2_VIF_STAT_VGW, 0x00000008); /* ps2tek: VIF I/O Registers "3 VGW - Stalled waiting for GIF (VIF1 only)"; pcsx2: pcsx2/Vif.h:36 */
PS2_HW_BITS(PS2_VIF_STAT_MRK, 0x00000040); /* ps2tek: VIF I/O Registers "6 MRK - MARK detected"; pcsx2: pcsx2/Vif.h:37 */
PS2_HW_BITS(PS2_VIF_STAT_DBF, 0x00000080); /* ps2tek: VIF I/O Registers "7 DBF - Double buffer flag (VIF1 only)"; pcsx2: pcsx2/Vif.h:38 */
PS2_HW_BITS(PS2_VIF_STAT_VSS, 0x00000100); /* ps2tek: VIF I/O Registers "8 VSS - Stalled after STOP was sent to FBRST"; pcsx2: pcsx2/Vif.h:39 */
PS2_HW_BITS(PS2_VIF_STAT_VFS, 0x00000200); /* ps2tek: VIF I/O Registers "9 VFS - Stalled after force break was sent to FBRST"; pcsx2: pcsx2/Vif.h:40 */
PS2_HW_BITS(PS2_VIF_STAT_VIS, 0x00000400); /* ps2tek: VIF I/O Registers "10 VIS - Stalled on interrupt"; pcsx2: pcsx2/Vif.h:41 */
PS2_HW_BITS(PS2_VIF_STAT_INT, 0x00000800); /* ps2tek: VIF I/O Registers "11 INT - Interrupt bit detected"; pcsx2: pcsx2/Vif.h:42 */
PS2_HW_BITS(PS2_VIF_STAT_ER0, 0x00001000); /* ps2tek: VIF I/O Registers "12 ER0 - DMAtag mismatch error"; pcsx2: pcsx2/Vif.h:43 */
PS2_HW_BITS(PS2_VIF_STAT_ER1, 0x00002000); /* ps2tek: VIF I/O Registers "13 ER1 - Invalid VIF command was sent"; pcsx2: pcsx2/Vif.h:44 */
PS2_HW_BITS(PS2_VIF_STAT_FDR, 0x00800000); /* ps2tek: VIF I/O Registers "23 FDR - FIFO direction (VIF1 only)"; pcsx2: pcsx2/Vif.h:45 */
PS2_HW_BITS(PS2_VIF_STAT_FQC, 0x1F000000); /* ps2tek: VIF I/O Registers "24-28 FQC - Amount of quadwords in FIFO"; pcsx2: pcsx2/Vif.h:46 */
PS2_HW_BITS(PS2_VIF_STAT_FQC_SHIFT, 24); /* ps2tek: VIF I/O Registers "24-28 FQC - Amount of quadwords in FIFO"; pcsx2: pcsx2/Vif.h:46 */
PS2_HW_BITS(PS2_VIF_STAT_VPS_IDLE, 0); /* ps2tek: VIF I/O Registers "0=Idle"; pcsx2: pcsx2/Vif.h:87 */
PS2_HW_BITS(PS2_VIF_STAT_VPS_WAIT, 1); /* ps2tek: VIF I/O Registers "1=Waiting for data following command"; pcsx2: pcsx2/Vif.h:31 */
PS2_HW_BITS(PS2_VIF_STAT_VPS_DECODE, 2); /* ps2tek: VIF I/O Registers "2=Decoding command"; pcsx2: pcsx2/Vif.h:32 */
PS2_HW_BITS(PS2_VIF_STAT_VPS_TRANSFER, 3); /* ps2tek: VIF I/O Registers "3=Decompressing/transferring data"; pcsx2: pcsx2/Vif.h:33 */
PS2_HW_BITS(PS2_VIF_FBRST_RST, 0x00000001); /* ps2tek: VIF I/O Registers "0 RST - Reset VIF including contents of FIFO when written to"; pcsx2: pcsx2/Vif.h:118 */
PS2_HW_BITS(PS2_VIF_FBRST_FBK, 0x00000002); /* ps2tek: VIF I/O Registers "1 FBK - Force break the VIF, causing an immediate stall"; pcsx2: pcsx2/Vif.h:119 */
PS2_HW_BITS(PS2_VIF_FBRST_STP, 0x00000004); /* ps2tek: VIF I/O Registers "2 STP - STOP the VIF, stalling it after it finishes the current command"; pcsx2: pcsx2/Vif.h:120 */
PS2_HW_BITS(PS2_VIF_FBRST_STC, 0x00000008); /* ps2tek: VIF I/O Registers "3 STC - Stall cancel."; pcsx2: pcsx2/Vif.h:121 */
PS2_HW_BITS(PS2_VIF_ERR_MII, 0x00000001); /* ps2tek: VIF I/O Registers "0 MII - Disable interrupt bit stalls and interrupts if set"; pcsx2: pcsx2/Vif.h:139 */
PS2_HW_BITS(PS2_VIF_ERR_ME0, 0x00000002); /* ps2tek: VIF I/O Registers "1 ME0 - Disable DMAtag mismatch error and stall if set"; pcsx2: pcsx2/Vif.h:140 */
PS2_HW_BITS(PS2_VIF_ERR_ME1, 0x00000004); /* ps2tek: VIF I/O Registers "2 ME1 - Disable invalid command error and stall if set"; pcsx2: pcsx2/Vif.h:141 */

/* ---- DMA Controller (DMAC): channels ---- */
/* channel 0: VIF0 (ps2tek: DMAC I/O "100080xxh VIF0") */
PS2_HW_ADDR(PS2_D0_CHCR, 0x10008000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:89; pcsx2: pcsx2/Hw.h:178 */
PS2_HW_ADDR(PS2_D0_MADR, 0x10008010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:90; pcsx2: pcsx2/Hw.h:179 */
PS2_HW_ADDR(PS2_D0_QWC, 0x10008020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:91; pcsx2: pcsx2/Hw.h:180 */
PS2_HW_ADDR(PS2_D0_TADR, 0x10008030); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:92; pcsx2: pcsx2/Hw.h:181 */
PS2_HW_ADDR(PS2_D0_ASR0, 0x10008040); /* ps2tek: DMAC I/O "1000xx40h Dn_ASR0 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:93; pcsx2: pcsx2/Hw.h:182 */
PS2_HW_ADDR(PS2_D0_ASR1, 0x10008050); /* ps2tek: DMAC I/O "1000xx50h Dn_ASR1 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:94; pcsx2: pcsx2/Hw.h:183 */
/* channel 1: VIF1 (ps2tek: DMAC I/O "100090xxh VIF1 (can act as PATH2 for GIF)") */
PS2_HW_ADDR(PS2_D1_CHCR, 0x10009000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:95; pcsx2: pcsx2/Hw.h:193 */
PS2_HW_ADDR(PS2_D1_MADR, 0x10009010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:96; pcsx2: pcsx2/Hw.h:194 */
PS2_HW_ADDR(PS2_D1_QWC, 0x10009020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:97; pcsx2: pcsx2/Hw.h:195 */
PS2_HW_ADDR(PS2_D1_TADR, 0x10009030); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:98; pcsx2: pcsx2/Hw.h:196 */
PS2_HW_ADDR(PS2_D1_ASR0, 0x10009040); /* ps2tek: DMAC I/O "1000xx40h Dn_ASR0 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:99; pcsx2: pcsx2/Hw.h:197 */
PS2_HW_ADDR(PS2_D1_ASR1, 0x10009050); /* ps2tek: DMAC I/O "1000xx50h Dn_ASR1 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:100; pcsx2: pcsx2/Hw.h:198 */
/* channel 2: GIF (ps2tek: DMAC I/O "1000A0xxh GIF (PATH3)") */
PS2_HW_ADDR(PS2_D2_CHCR, 0x1000A000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:101; pcsx2: pcsx2/Hw.h:208 */
PS2_HW_ADDR(PS2_D2_MADR, 0x1000A010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:102; pcsx2: pcsx2/Hw.h:209 */
PS2_HW_ADDR(PS2_D2_QWC, 0x1000A020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:103; pcsx2: pcsx2/Hw.h:210 */
PS2_HW_ADDR(PS2_D2_TADR, 0x1000A030); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:104; pcsx2: pcsx2/Hw.h:211 */
PS2_HW_ADDR(PS2_D2_ASR0, 0x1000A040); /* ps2tek: DMAC I/O "1000xx40h Dn_ASR0 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:105; pcsx2: pcsx2/Hw.h:212 */
PS2_HW_ADDR(PS2_D2_ASR1, 0x1000A050); /* ps2tek: DMAC I/O "1000xx50h Dn_ASR1 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:106; pcsx2: pcsx2/Hw.h:213 */
/* channel 3: IPU_FROM (ps2tek: DMAC I/O "1000B0xxh IPU_FROM") */
PS2_HW_ADDR(PS2_D3_CHCR, 0x1000B000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:107; pcsx2: pcsx2/Hw.h:223 */
PS2_HW_ADDR(PS2_D3_MADR, 0x1000B010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:108; pcsx2: pcsx2/Hw.h:224 */
PS2_HW_ADDR(PS2_D3_QWC, 0x1000B020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:109; pcsx2: pcsx2/Hw.h:225 */
/* channel 4: IPU_TO (ps2tek: DMAC I/O "1000B4xxh IPU_TO") */
PS2_HW_ADDR(PS2_D4_CHCR, 0x1000B400); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:110; pcsx2: pcsx2/Hw.h:232 */
PS2_HW_ADDR(PS2_D4_MADR, 0x1000B410); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:111; pcsx2: pcsx2/Hw.h:233 */
PS2_HW_ADDR(PS2_D4_QWC, 0x1000B420); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:112; pcsx2: pcsx2/Hw.h:234 */
PS2_HW_ADDR(PS2_D4_TADR, 0x1000B430); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:113; pcsx2: pcsx2/Hw.h:235 */
/* channel 5: SIF0 (ps2tek: DMAC I/O "1000C0xxh SIF0 (from IOP)") */
PS2_HW_ADDR(PS2_D5_CHCR, 0x1000C000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:114; pcsx2: pcsx2/Hw.h:243 */
PS2_HW_ADDR(PS2_D5_MADR, 0x1000C010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:115; pcsx2: pcsx2/Hw.h:244 */
PS2_HW_ADDR(PS2_D5_QWC, 0x1000C020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:116; pcsx2: pcsx2/Hw.h:245 */
/* channel 6: SIF1 (ps2tek: DMAC I/O "1000C4xxh SIF1 (to IOP)") */
PS2_HW_ADDR(PS2_D6_CHCR, 0x1000C400); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:117; pcsx2: pcsx2/Hw.h:252 */
PS2_HW_ADDR(PS2_D6_MADR, 0x1000C410); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:118; pcsx2: pcsx2/Hw.h:253 */
PS2_HW_ADDR(PS2_D6_QWC, 0x1000C420); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:119; pcsx2: pcsx2/Hw.h:254 */
PS2_HW_ADDR(PS2_D6_TADR, 0x1000C430); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:120; pcsx2: pcsx2/Hw.h:255 */
/* channel 7: SIF2 (ps2tek: DMAC I/O "1000C8xxh SIF2 (bidirectional, used for PSX mode and debugging)") */
PS2_HW_ADDR(PS2_D7_CHCR, 0x1000C800); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:121; pcsx2: pcsx2/Hw.h:263 */
PS2_HW_ADDR(PS2_D7_MADR, 0x1000C810); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:122; pcsx2: pcsx2/Hw.h:264 */
PS2_HW_ADDR(PS2_D7_QWC, 0x1000C820); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:123; pcsx2: pcsx2/Hw.h:265 */
/* channel 8: SPR_FROM (ps2tek: DMAC I/O "1000D0xxh SPR_FROM") */
PS2_HW_ADDR(PS2_D8_CHCR, 0x1000D000); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:124; pcsx2: pcsx2/Hw.h:272 */
PS2_HW_ADDR(PS2_D8_MADR, 0x1000D010); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:125; pcsx2: pcsx2/Hw.h:273 */
PS2_HW_ADDR(PS2_D8_QWC, 0x1000D020); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:126; pcsx2: pcsx2/Hw.h:274 */
PS2_HW_ADDR(PS2_D8_SADR, 0x1000D080); /* ps2tek: DMAC I/O "1000xx80h Dn_SADR - Channel scratchpad address (R/W)"; ps2sdk: common/include/ee_regs.h:127; pcsx2: pcsx2/Hw.h:275 */
/* channel 9: SPR_TO (ps2tek: DMAC I/O "1000D4xxh SPR_TO") */
PS2_HW_ADDR(PS2_D9_CHCR, 0x1000D400); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:128; pcsx2: pcsx2/Hw.h:283 */
PS2_HW_ADDR(PS2_D9_MADR, 0x1000D410); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:129; pcsx2: pcsx2/Hw.h:284 */
PS2_HW_ADDR(PS2_D9_QWC, 0x1000D420); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:130; pcsx2: pcsx2/Hw.h:285 */
PS2_HW_ADDR(PS2_D9_TADR, 0x1000D430); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:131; pcsx2: pcsx2/Hw.h:286 */
PS2_HW_ADDR(PS2_D9_SADR, 0x1000D480); /* ps2tek: DMAC I/O "1000xx80h Dn_SADR - Channel scratchpad address (R/W)"; ps2sdk: common/include/ee_regs.h:132; pcsx2: pcsx2/Hw.h:287 */
/* Register offsets from a channel's CHCR address (PS2_Dn_CHCR + offset). */
PS2_HW_BITS(PS2_DMA_OFS_CHCR, 0x00); /* ps2tek: DMAC I/O "1000xx00h Dn_CHCR - Channel control (R/W)"; ps2sdk: common/include/ee_regs.h:89 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_MADR, 0x10); /* ps2tek: DMAC I/O "1000xx10h Dn_MADR - Channel address (R/W)"; ps2sdk: common/include/ee_regs.h:90 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_QWC, 0x20); /* ps2tek: DMAC I/O "1000xx20h Dn_QWC - Quadword count (R/W)"; ps2sdk: common/include/ee_regs.h:91 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_TADR, 0x30); /* ps2tek: DMAC I/O "1000xx30h Dn_TADR - Channel tag address (R/W)"; ps2sdk: common/include/ee_regs.h:92 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_ASR0, 0x40); /* ps2tek: DMAC I/O "1000xx40h Dn_ASR0 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:93 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_ASR1, 0x50); /* ps2tek: DMAC I/O "1000xx50h Dn_ASR1 - Channel saved tag address (R/W)"; ps2sdk: common/include/ee_regs.h:94 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_DMA_OFS_SADR, 0x80); /* ps2tek: DMAC I/O "1000xx80h Dn_SADR - Channel scratchpad address (R/W)"; ps2sdk: common/include/ee_regs.h:127 (offset = this address minus the channel's CHCR address) */
PS2_HW_BITS(PS2_CHCR_DIR, 0x00000001); /* ps2tek: DMAC I/O "0 DIR - Direction (0=to memory, 1=from memory)"; ps2sdk: ee/dma/include/dma_registers.h:104; pcsx2: pcsx2/Dmac.h:112 */
PS2_HW_BITS(PS2_CHCR_MOD, 0x0000000C); /* ps2tek: DMAC I/O "2-3 MOD - Mode (0=normal, 1=chain, 2=interleave)"; ps2sdk: ee/dma/include/dma_registers.h:104; pcsx2: pcsx2/Dmac.h:114 */
PS2_HW_BITS(PS2_CHCR_ASP, 0x00000030); /* ps2tek: DMAC I/O "4-5 ASP - Address stack pointer"; ps2sdk: ee/dma/include/dma_registers.h:105; pcsx2: pcsx2/Dmac.h:115 */
PS2_HW_BITS(PS2_CHCR_TTE, 0x00000040); /* ps2tek: DMAC I/O "6 TTE - Transfer DMAtag (only in source chain mode)"; ps2sdk: ee/dma/include/dma_registers.h:105; pcsx2: pcsx2/Dmac.h:116 */
PS2_HW_BITS(PS2_CHCR_TIE, 0x00000080); /* ps2tek: DMAC I/O "7 TIE - Enable IRQ bit in DMAtag"; ps2sdk: ee/dma/include/dma_registers.h:106; pcsx2: pcsx2/Dmac.h:117 */
PS2_HW_BITS(PS2_CHCR_STR, 0x00000100); /* ps2tek: DMAC I/O "8 STR - Start/busy"; ps2sdk: ee/dma/include/dma_registers.h:106; pcsx2: pcsx2/Dmac.h:118 */
PS2_HW_BITS(PS2_CHCR_TAG, 0xFFFF0000); /* ps2tek: DMAC I/O "16-31 TAG - Bits 16-31 of most recently read DMAtag"; ps2sdk: ee/dma/include/dma_registers.h:107; pcsx2: pcsx2/Dmac.h:120 */
PS2_HW_BITS(PS2_CHCR_MOD_SHIFT, 2); /* ps2tek: DMAC I/O "2-3 MOD - Mode (0=normal, 1=chain, 2=interleave)"; pcsx2: pcsx2/Dmac.h:114 */
PS2_HW_BITS(PS2_CHCR_MOD_NORMAL, 0); /* ps2tek: DMAC I/O "2-3 MOD - Mode (0=normal, 1=chain, 2=interleave)"; pcsx2: pcsx2/Dmac.h:58 */
PS2_HW_BITS(PS2_CHCR_MOD_CHAIN, 1); /* ps2tek: DMAC I/O "2-3 MOD - Mode (0=normal, 1=chain, 2=interleave)"; pcsx2: pcsx2/Dmac.h:59 */
PS2_HW_BITS(PS2_CHCR_MOD_INTERLEAVE, 2); /* ps2tek: DMAC I/O "2-3 MOD - Mode (0=normal, 1=chain, 2=interleave)"; pcsx2: pcsx2/Dmac.h:60 */
PS2_HW_BITS(PS2_DMA_ADDR_SPR, 0x80000000); /* ps2tek: DMAC I/O "31 Memory selection (0=RAM, 1=scratchpad)"; pcsx2: pcsx2/Dmac.h:449 */
PS2_HW_BITS(PS2_DMA_ADDR_MASK, 0x7FFFFFFF); /* ps2tek: DMAC I/O "0-30 Address (lower 4 bits must be zero)"; pcsx2: pcsx2/Dmac.h:448 */
PS2_HW_BITS(PS2_DMA_QWC_MASK, 0x0000FFFF); /* ps2tek: DMAC I/O "0-15 Quadwords"; ps2sdk: ee/dma/include/dma_registers.h:123 */
PS2_HW_BITS(PS2_DMA_SADR_MASK, 0x00003FFF); /* ps2tek: DMAC I/O "0-13 Address (lower 4 bits must be zero)"; ps2sdk: ee/dma/include/dma_registers.h:121 */

/* ---- DMA Controller (DMAC): common registers ---- */
PS2_HW_ADDR(PS2_D_CTRL, 0x1000E000); /* ps2tek: DMAC I/O "1000E000h D_CTRL - DMAC control (R/W)"; ps2sdk: common/include/ee_regs.h:133; pcsx2: pcsx2/Hw.h:295 */
PS2_HW_ADDR(PS2_D_STAT, 0x1000E010); /* ps2tek: DMAC I/O "1000E010h D_STAT - DMAC interrupt status (R/W)"; ps2sdk: common/include/ee_regs.h:134; pcsx2: pcsx2/Hw.h:296 */
PS2_HW_ADDR(PS2_D_PCR, 0x1000E020); /* ps2tek: DMAC I/O "1000E020h D_PCR - DMAC priority control (R/W)"; ps2sdk: common/include/ee_regs.h:135; pcsx2: pcsx2/Hw.h:297 */
PS2_HW_ADDR(PS2_D_SQWC, 0x1000E030); /* ps2tek: DMAC I/O "1000E030h D_SQWC - DMAC skip quadword (R/W)"; ps2sdk: common/include/ee_regs.h:136; pcsx2: pcsx2/Hw.h:298 */
PS2_HW_ADDR(PS2_D_RBSR, 0x1000E040); /* ps2tek: DMAC I/O "1000E040h D_RBSR - DMAC ringbuffer size (R/W)"; ps2sdk: common/include/ee_regs.h:137; pcsx2: pcsx2/Hw.h:299 */
PS2_HW_ADDR(PS2_D_RBOR, 0x1000E050); /* ps2tek: DMAC I/O "1000E050h D_RBOR - DMAC ringbuffer offset (R/W)"; ps2sdk: common/include/ee_regs.h:138; pcsx2: pcsx2/Hw.h:300 */
PS2_HW_ADDR(PS2_D_STADR, 0x1000E060); /* ps2tek: I/O Maps "1000E060h 4h D_STADR - DMAC stall address"; ps2sdk: common/include/ee_regs.h:139; pcsx2: pcsx2/Hw.h:301 */
PS2_HW_ADDR(PS2_D_ENABLER, 0x1000F520); /* ps2tek: DMAC I/O "1000F520h D_ENABLER - DMAC disabled status (R)"; ps2sdk: common/include/ee_regs.h:187; pcsx2: pcsx2/Hw.h:329 */
PS2_HW_ADDR(PS2_D_ENABLEW, 0x1000F590); /* ps2tek: DMAC I/O "1000F590h D_ENABLEW - DMAC disable (W)"; ps2sdk: common/include/ee_regs.h:188; pcsx2: pcsx2/Hw.h:330 */
PS2_HW_BITS(PS2_D_ENABLE_CPND, 0x00010000); /* ps2tek: DMAC I/O "16 DMAC disabled"; ps2sdk: ee/dma/include/dma_registers.h:98 */
PS2_HW_BITS(PS2_D_CTRL_DMAE, 0x00000001); /* ps2tek: DMAC I/O "0 DMA enable"; ps2sdk: ee/dma/include/dma_registers.h:75; pcsx2: pcsx2/Dmac.h:319 */
PS2_HW_BITS(PS2_D_CTRL_RELE, 0x00000002); /* ps2tek: DMAC I/O "1 Cycle stealing on"; ps2sdk: ee/dma/include/dma_registers.h:75; pcsx2: pcsx2/Dmac.h:320 */
PS2_HW_BITS(PS2_D_CTRL_MFD, 0x0000000C); /* ps2tek: DMAC I/O "2-3 MFIFO drain channel"; ps2sdk: ee/dma/include/dma_registers.h:76; pcsx2: pcsx2/Dmac.h:321 */
PS2_HW_BITS(PS2_D_CTRL_STS, 0x00000030); /* ps2tek: DMAC I/O "4-5 Stall control channel"; ps2sdk: ee/dma/include/dma_registers.h:76; pcsx2: pcsx2/Dmac.h:322 */
PS2_HW_BITS(PS2_D_CTRL_STD, 0x000000C0); /* ps2tek: DMAC I/O "6-7 Stall control drain channel"; ps2sdk: ee/dma/include/dma_registers.h:77; pcsx2: pcsx2/Dmac.h:323 */
PS2_HW_BITS(PS2_D_CTRL_RCYC, 0x00000700); /* ps2tek: DMAC I/O "8-10 Release cycle period"; ps2sdk: ee/dma/include/dma_registers.h:77; pcsx2: pcsx2/Dmac.h:324 */
PS2_HW_BITS(PS2_D_STAT_CIS, 0x000003FF); /* ps2tek: DMAC I/O "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"; ps2sdk: ee/dma/include/dma_registers.h:80; pcsx2: pcsx2/Dmac.h:342 */
PS2_HW_BITS(PS2_D_STAT_SIS, 0x00002000); /* ps2tek: DMAC I/O "13 DMA stall interrupt status"; ps2sdk: ee/dma/include/dma_registers.h:80; pcsx2: pcsx2/Dmac.h:225 */
PS2_HW_BITS(PS2_D_STAT_MEIS, 0x00004000); /* ps2tek: DMAC I/O "14 MFIFO empty interrupt status"; ps2sdk: ee/dma/include/dma_registers.h:81; pcsx2: pcsx2/Dmac.h:226 */
PS2_HW_BITS(PS2_D_STAT_BEIS, 0x00008000); /* ps2tek: DMAC I/O "15 BUSERR interrupt status"; ps2sdk: ee/dma/include/dma_registers.h:81; pcsx2: pcsx2/Dmac.h:227 */
PS2_HW_BITS(PS2_D_STAT_CIM, 0x03FF0000); /* ps2tek: DMAC I/O "16-25 Channel interrupt mask (1=enabled, write 1 to reverse)"; ps2sdk: ee/dma/include/dma_registers.h:82; pcsx2: pcsx2/Dmac.h:347 */
PS2_HW_BITS(PS2_D_STAT_SIM, 0x20000000); /* ps2tek: DMAC I/O "29 Stall interrupt mask"; ps2sdk: ee/dma/include/dma_registers.h:82; pcsx2: pcsx2/Dmac.h:228 */
PS2_HW_BITS(PS2_D_STAT_MEIM, 0x40000000); /* ps2tek: DMAC I/O "30 MFIFO empty mask"; ps2sdk: ee/dma/include/dma_registers.h:83; pcsx2: pcsx2/Dmac.h:229 */
PS2_HW_BITS(PS2_D_STAT_CIM_SHIFT, 16); /* ps2tek: DMAC I/O "16-25 Channel interrupt mask (1=enabled, write 1 to reverse)"; ps2sdk: ee/dma/include/dma_registers.h:82 */
/* Per-channel D_STAT status / mask bit for DMAC channel ch (0-9). Same citations as PS2_D_STAT_CIS / PS2_D_STAT_CIM. */
#define PS2_D_STAT_CIS_CH(ch) ((uint32_t)(UINT32_C(1) << (ch)))
#define PS2_D_STAT_CIM_CH(ch) ((uint32_t)(UINT32_C(1) << (16 + (ch))))
PS2_HW_BITS(PS2_D_PCR_CPC, 0x000003FF); /* ps2tek: DMAC I/O "0-9 COP0 condition control"; ps2sdk: ee/dma/include/dma_registers.h:86; pcsx2: pcsx2/Dmac.h:373 */
PS2_HW_BITS(PS2_D_PCR_CDE, 0x03FF0000); /* ps2tek: DMAC I/O "16-25 Channel priority (0=Channel disabled, only if D_PCR.31 is true)"; ps2sdk: ee/dma/include/dma_registers.h:86; pcsx2: pcsx2/Dmac.h:375 */
PS2_HW_BITS(PS2_D_PCR_PCE, 0x80000000); /* ps2tek: DMAC I/O "31 Priority enable"; ps2sdk: ee/dma/include/dma_registers.h:87; pcsx2: pcsx2/Dmac.h:377 */

/* ---- DMAC interrupt causes (bit index in D_STAT; also the cause number passed to AddDmacHandler) ---- */
PS2_HW_BITS(PS2_DMAC_VIF0, 0); /* ps2tek: DMAC I/O "100080xxh VIF0" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:117; pcsx2: pcsx2/R5900.h:368 */
PS2_HW_BITS(PS2_DMAC_VIF1, 1); /* ps2tek: DMAC I/O "100090xxh VIF1 (can act as PATH2 for GIF)" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:118; pcsx2: pcsx2/R5900.h:369 */
PS2_HW_BITS(PS2_DMAC_GIF, 2); /* ps2tek: DMAC I/O "1000A0xxh GIF (PATH3)" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:119; pcsx2: pcsx2/R5900.h:370 */
PS2_HW_BITS(PS2_DMAC_FROM_IPU, 3); /* ps2tek: DMAC I/O "1000B0xxh IPU_FROM" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:120; pcsx2: pcsx2/R5900.h:371 */
PS2_HW_BITS(PS2_DMAC_TO_IPU, 4); /* ps2tek: DMAC I/O "1000B4xxh IPU_TO" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:121; pcsx2: pcsx2/R5900.h:372 */
PS2_HW_BITS(PS2_DMAC_SIF0, 5); /* ps2tek: DMAC I/O "1000C0xxh SIF0 (from IOP)" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:122; pcsx2: pcsx2/R5900.h:373 */
PS2_HW_BITS(PS2_DMAC_SIF1, 6); /* ps2tek: DMAC I/O "1000C4xxh SIF1 (to IOP)" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:123; pcsx2: pcsx2/R5900.h:374 */
PS2_HW_BITS(PS2_DMAC_SIF2, 7); /* ps2tek: DMAC I/O "1000C8xxh SIF2 (bidirectional, used for PSX mode and debugging)" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:124; pcsx2: pcsx2/R5900.h:375 */
PS2_HW_BITS(PS2_DMAC_FROM_SPR, 8); /* ps2tek: DMAC I/O "1000D0xxh SPR_FROM" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:125; pcsx2: pcsx2/R5900.h:376 */
PS2_HW_BITS(PS2_DMAC_TO_SPR, 9); /* ps2tek: DMAC I/O "1000D4xxh SPR_TO" (D_STAT bit: "0-9 Channel interrupt status (1=IRQ, write 1 to clear)"); ps2sdk: ee/kernel/include/kernel.h:126; pcsx2: pcsx2/R5900.h:377 */
PS2_HW_BITS(PS2_DMAC_STALL, 13); /* ps2tek: DMAC I/O "13 DMA stall interrupt status"; ps2sdk: ee/kernel/include/kernel.h:128; pcsx2: pcsx2/R5900.h:383 */
PS2_HW_BITS(PS2_DMAC_MFIFO_EMPTY, 14); /* ps2tek: DMAC I/O "14 MFIFO empty interrupt status"; ps2sdk: ee/kernel/include/kernel.h:129; pcsx2: pcsx2/R5900.h:384 */
PS2_HW_BITS(PS2_DMAC_BUS_ERROR, 15); /* ps2tek: DMAC I/O "15 BUSERR interrupt status"; ps2sdk: ee/kernel/include/kernel.h:130; pcsx2: pcsx2/R5900.h:385 */

/* ---- Interrupt Controller (INTC) ---- */
PS2_HW_ADDR(PS2_INTC_STAT, 0x1000F000); /* ps2tek: EE Interrupt Controller (INTC) "1000F000h INTC_STAT - Interrupt status register (R=Status, W=Acknowledge)"; ps2sdk: common/include/ee_regs.h:140; pcsx2: pcsx2/Hw.h:304 */
PS2_HW_ADDR(PS2_INTC_MASK, 0x1000F010); /* ps2tek: EE Interrupt Controller (INTC) "1000F010h INTC_MASK - Interrupt mask register (R/W)"; ps2sdk: common/include/ee_regs.h:141; pcsx2: pcsx2/Hw.h:305 */
PS2_HW_BITS(PS2_INTC_GS, 0); /* ps2tek: EE Interrupt Controller (INTC) "0 IRQ0 GS interrupt"; ps2sdk: ee/kernel/include/kernel.h:85; pcsx2: pcsx2/Dmac.h:206 */
PS2_HW_BITS(PS2_INTC_SBUS, 1); /* ps2tek: EE Interrupt Controller (INTC) "1 IRQ1 SBUS"; ps2sdk: ee/kernel/include/kernel.h:86; pcsx2: pcsx2/Dmac.h:207 */
PS2_HW_BITS(PS2_INTC_VBLANK_S, 2); /* ps2tek: EE Interrupt Controller (INTC) "2 IRQ2 VBLANK start"; ps2sdk: ee/kernel/include/kernel.h:87; pcsx2: pcsx2/Dmac.h:208 */
PS2_HW_BITS(PS2_INTC_VBLANK_E, 3); /* ps2tek: EE Interrupt Controller (INTC) "3 IRQ3 VBLANK end"; ps2sdk: ee/kernel/include/kernel.h:88; pcsx2: pcsx2/Dmac.h:209 */
PS2_HW_BITS(PS2_INTC_VIF0, 4); /* ps2tek: EE Interrupt Controller (INTC) "4 IRQ4 VIF0"; ps2sdk: ee/kernel/include/kernel.h:89; pcsx2: pcsx2/Dmac.h:210 */
PS2_HW_BITS(PS2_INTC_VIF1, 5); /* ps2tek: EE Interrupt Controller (INTC) "5 IRQ5 VIF1"; ps2sdk: ee/kernel/include/kernel.h:90; pcsx2: pcsx2/Dmac.h:211 */
PS2_HW_BITS(PS2_INTC_VU0, 6); /* ps2tek: EE Interrupt Controller (INTC) "6 IRQ6 VU0"; ps2sdk: ee/kernel/include/kernel.h:91; pcsx2: pcsx2/Dmac.h:212 */
PS2_HW_BITS(PS2_INTC_VU1, 7); /* ps2tek: EE Interrupt Controller (INTC) "7 IRQ7 VU1"; ps2sdk: ee/kernel/include/kernel.h:92; pcsx2: pcsx2/Dmac.h:213 */
PS2_HW_BITS(PS2_INTC_IPU, 8); /* ps2tek: EE Interrupt Controller (INTC) "8 IRQ8 IPU"; ps2sdk: ee/kernel/include/kernel.h:93; pcsx2: pcsx2/Dmac.h:214 */
PS2_HW_BITS(PS2_INTC_TIM0, 9); /* ps2tek: EE Interrupt Controller (INTC) "9 IRQ9 Timer 0"; ps2sdk: ee/kernel/include/kernel.h:94; pcsx2: pcsx2/Dmac.h:215 */
PS2_HW_BITS(PS2_INTC_TIM1, 10); /* ps2tek: EE Interrupt Controller (INTC) "10 IRQ10 Timer 1"; ps2sdk: ee/kernel/include/kernel.h:95; pcsx2: pcsx2/Dmac.h:216 */
PS2_HW_BITS(PS2_INTC_TIM2, 11); /* ps2tek: EE Interrupt Controller (INTC) "11 IRQ11 Timer 2"; ps2sdk: ee/kernel/include/kernel.h:96; pcsx2: pcsx2/Dmac.h:217 */
PS2_HW_BITS(PS2_INTC_TIM3, 12); /* ps2tek: EE Interrupt Controller (INTC) "12 IRQ12 Timer 3"; ps2sdk: ee/kernel/include/kernel.h:97; pcsx2: pcsx2/Dmac.h:218 */
PS2_HW_BITS(PS2_INTC_SFIFO, 13); /* ps2tek: EE Interrupt Controller (INTC) "13 IRQ13 SFIFO"; ps2sdk: ee/kernel/include/kernel.h:98; pcsx2: pcsx2/Dmac.h:219 */
PS2_HW_BITS(PS2_INTC_VU0WD, 14); /* ps2tek: EE Interrupt Controller (INTC) "14 IRQ14 VU0 Watchdog"; ps2sdk: ee/kernel/include/kernel.h:99; pcsx2: pcsx2/Dmac.h:220 */
/* INTC cause 15: not defined by ps2tek, ps2sdk or PCSX2 (UNVERIFIED - deliberately no constant). */
/* INTC_STAT / INTC_MASK bit for a cause number. ps2tek: EE Interrupt Controller (INTC) "Status: Read INTC_STAT (1=IRQ raised)" */
#define PS2_INTC_BIT(cause) ((uint32_t)(UINT32_C(1) << (cause)))

/* ---- Subsystem Interface (SIF / SBUS), EE side ---- */
PS2_HW_ADDR(PS2_SIF_MSCOM, 0x1000F200); /* ps2tek: SIF Registers "1000F200h/1D000000h SIF_MSCOM (Only writable by EE)"; ps2sdk: common/include/ee_regs.h:155; pcsx2: pcsx2/Hw.h:316 */
PS2_HW_ADDR(PS2_SIF_SMCOM, 0x1000F210); /* ps2tek: SIF Registers "1000F210h/1D000010h SIF_SMCOM (Only writable by IOP)"; ps2sdk: common/include/ee_regs.h:156; pcsx2: pcsx2/Hw.h:317 */
PS2_HW_ADDR(PS2_SIF_MSFLG, 0x1000F220); /* ps2tek: SIF Registers "1000F220h/1D000020h SIF_MSFLG (IOP writes mask)"; ps2sdk: common/include/ee_regs.h:157; pcsx2: pcsx2/Hw.h:318 */
PS2_HW_ADDR(PS2_SIF_SMFLG, 0x1000F230); /* ps2tek: SIF Registers "1000F230h/1D000030h SIF_SMFLG (EE writes mask)"; ps2sdk: common/include/ee_regs.h:158; pcsx2: pcsx2/Hw.h:319 */
PS2_HW_ADDR(PS2_SIF_CTRL, 0x1000F240); /* ps2tek: I/O Maps "1000F240h 4h Control register"; ps2sdk: common/include/ee_regs.h:159; pcsx2: pcsx2/Hw.h:320 */
PS2_HW_ADDR(PS2_SIF_BD6, 0x1000F260); /* ps2tek: SIF_BD6 "1000F260h/1D000060h SIF_BD6"; ps2sdk: common/include/ee_regs.h:161; pcsx2: pcsx2/Hw.h:322 */

/* ---- Misc EE registers ---- */
PS2_HW_ADDR(PS2_SIO_TXFIFO, 0x1000F180); /* ps2tek: I/O Maps "1000F180h 1h KPUTCHAR - Console output"; ps2sdk: common/include/ee_regs.h:150; pcsx2: pcsx2/Hw.h:313 */
/* NOTE: ps2tek's I/O map labels F430 as MCH_DRD and F440 as MCH_RICM; its own "EE RDRAM initialization"
 * code and PCSX2 both store MCH_RICM on writes to F430 and MCH_DRD on writes to F440. Names follow the latter. */
PS2_HW_ADDR(PS2_MCH_RICM, 0x1000F430); /* ps2tek: EE RDRAM initialization "case 0x1000f430:"; pcsx2: pcsx2/Hw.h:326 */
PS2_HW_ADDR(PS2_MCH_DRD, 0x1000F440); /* ps2tek: EE RDRAM initialization "case 0x1000f440:"; pcsx2: pcsx2/Hw.h:327 */

/* ---- GS privileged registers ---- */
PS2_HW_ADDR(PS2_GS_PMODE, 0x12000000); /* ps2tek: Privileged GS registers "12000000h 8h PMODE - various PCRTC controls"; ps2sdk: common/include/ee_regs.h:189; pcsx2: pcsx2/Hw.h:335 */
PS2_HW_ADDR(PS2_GS_SMODE1, 0x12000010); /* ps2tek: Privileged GS registers "12000010h 8h SMODE1"; ps2sdk: common/include/ee_regs.h:190; pcsx2: pcsx2/Hw.h:336 */
PS2_HW_ADDR(PS2_GS_SMODE2, 0x12000020); /* ps2tek: Privileged GS registers "12000020h 8h SMODE2"; ps2sdk: common/include/ee_regs.h:191; pcsx2: pcsx2/Hw.h:337 */
PS2_HW_ADDR(PS2_GS_SRFSH, 0x12000030); /* ps2tek: Privileged GS registers "12000030h 8h SRFSH"; ps2sdk: common/include/ee_regs.h:192; pcsx2: pcsx2/Hw.h:338 */
PS2_HW_ADDR(PS2_GS_SYNCH1, 0x12000040); /* ps2tek: Privileged GS registers "12000040h 8h SYNCH1"; ps2sdk: common/include/ee_regs.h:193; pcsx2: pcsx2/Hw.h:339 */
PS2_HW_ADDR(PS2_GS_SYNCH2, 0x12000050); /* ps2tek: Privileged GS registers "12000050h 8h SYNCH2"; ps2sdk: common/include/ee_regs.h:194; pcsx2: pcsx2/Hw.h:340 */
PS2_HW_ADDR(PS2_GS_SYNCV, 0x12000060); /* ps2tek: Privileged GS registers "12000060h 8h SYNCV"; ps2sdk: common/include/ee_regs.h:195; pcsx2: pcsx2/Hw.h:341 */
PS2_HW_ADDR(PS2_GS_DISPFB1, 0x12000070); /* ps2tek: Privileged GS registers "12000070h 8h DISPFB1 - display buffer for output circuit 1"; ps2sdk: common/include/ee_regs.h:196; pcsx2: pcsx2/Hw.h:342 */
PS2_HW_ADDR(PS2_GS_DISPLAY1, 0x12000080); /* ps2tek: Privileged GS registers "12000080h 8h DISPLAY1 - output circuit 1 control"; ps2sdk: common/include/ee_regs.h:197; pcsx2: pcsx2/Hw.h:343 */
PS2_HW_ADDR(PS2_GS_DISPFB2, 0x12000090); /* ps2tek: Privileged GS registers "12000090h 8h DISPFB2 - display buffer for output circuit 2"; ps2sdk: common/include/ee_regs.h:198; pcsx2: pcsx2/Hw.h:344 */
PS2_HW_ADDR(PS2_GS_DISPLAY2, 0x120000A0); /* ps2tek: Privileged GS registers "120000A0h 8h DISPLAY2 - output circuit 2 control"; ps2sdk: common/include/ee_regs.h:199; pcsx2: pcsx2/Hw.h:345 */
PS2_HW_ADDR(PS2_GS_EXTBUF, 0x120000B0); /* ps2tek: Privileged GS registers "120000B0h 8h EXTBUF"; ps2sdk: common/include/ee_regs.h:200; pcsx2: pcsx2/Hw.h:346 */
PS2_HW_ADDR(PS2_GS_EXTDATA, 0x120000C0); /* ps2tek: Privileged GS registers "120000C0h 8h EXTDATA"; ps2sdk: common/include/ee_regs.h:201; pcsx2: pcsx2/Hw.h:347 */
PS2_HW_ADDR(PS2_GS_EXTWRITE, 0x120000D0); /* ps2tek: Privileged GS registers "120000D0h 8h EXTWRITE"; ps2sdk: common/include/ee_regs.h:202; pcsx2: pcsx2/Hw.h:348 */
PS2_HW_ADDR(PS2_GS_BGCOLOR, 0x120000E0); /* ps2tek: Privileged GS registers "120000E0h 8h BGCOLOR - background color"; ps2sdk: common/include/ee_regs.h:203; pcsx2: pcsx2/Hw.h:349 */
PS2_HW_ADDR(PS2_GS_CSR, 0x12001000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register"; ps2sdk: common/include/ee_regs.h:204; pcsx2: pcsx2/Hw.h:350 */
PS2_HW_ADDR(PS2_GS_IMR, 0x12001010); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control"; ps2sdk: common/include/ee_regs.h:205; pcsx2: pcsx2/Hw.h:351 */
PS2_HW_ADDR(PS2_GS_BUSDIR, 0x12001040); /* ps2tek: Privileged GS registers "12001040h 8h BUSDIR - transfer direction"; ps2sdk: common/include/ee_regs.h:206; pcsx2: pcsx2/Hw.h:352 */
PS2_HW_ADDR(PS2_GS_SIGLBLID, 0x12001080); /* ps2tek: Privileged GS registers "12001080h 8h SIGLBLID - signal"; ps2sdk: common/include/ee_regs.h:207; pcsx2: pcsx2/Hw.h:353 */
/* CSR / IMR / BUSDIR bit layouts: ps2tek lists these registers but does not document their bits,
 * so each mask below cites BOTH ps2sdk and PCSX2 (they agree). Low 32 bits of the 64-bit register. */
PS2_HW_BITS(PS2_GS_CSR_SIGNAL, 0x00000001); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:62; pcsx2: pcsx2/GS.h:41 */
PS2_HW_BITS(PS2_GS_CSR_FINISH, 0x00000002); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:62; pcsx2: pcsx2/GS.h:49 */
PS2_HW_BITS(PS2_GS_CSR_HSINT, 0x00000004); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:63; pcsx2: pcsx2/GS.h:58 */
PS2_HW_BITS(PS2_GS_CSR_VSINT, 0x00000008); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:63; pcsx2: pcsx2/GS.h:67 */
PS2_HW_BITS(PS2_GS_CSR_EDWINT, 0x00000010); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:64; pcsx2: pcsx2/GS.h:75 */
PS2_HW_BITS(PS2_GS_CSR_FLUSH, 0x00000100); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:65; pcsx2: pcsx2/GS.h:86 */
PS2_HW_BITS(PS2_GS_CSR_RESET, 0x00000200); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:66; pcsx2: pcsx2/GS.h:94 */
PS2_HW_BITS(PS2_GS_CSR_NFIELD, 0x00001000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:66; pcsx2: pcsx2/GS.h:100 */
PS2_HW_BITS(PS2_GS_CSR_FIELD, 0x00002000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:67; pcsx2: pcsx2/GS.h:105 */
PS2_HW_BITS(PS2_GS_CSR_FIFO, 0x0000C000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:67; pcsx2: pcsx2/GS.h:113 */
PS2_HW_BITS(PS2_GS_CSR_REV, 0x00FF0000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:68; pcsx2: pcsx2/GS.h:116 */
PS2_HW_BITS(PS2_GS_CSR_ID, 0xFF000000); /* ps2tek: Privileged GS registers "12001000h 8h GS_CSR - control register" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:68; pcsx2: pcsx2/GS.h:119 */
PS2_HW_BITS(PS2_GS_IMR_SIGMSK, 0x00000100); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:94; pcsx2: pcsx2/GS.h:172 */
PS2_HW_BITS(PS2_GS_IMR_FINISHMSK, 0x00000200); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:94; pcsx2: pcsx2/GS.h:173 */
PS2_HW_BITS(PS2_GS_IMR_HSMSK, 0x00000400); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:95; pcsx2: pcsx2/GS.h:174 */
PS2_HW_BITS(PS2_GS_IMR_VSMSK, 0x00000800); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:95; pcsx2: pcsx2/GS.h:175 */
PS2_HW_BITS(PS2_GS_IMR_EDWMSK, 0x00001000); /* ps2tek: Privileged GS registers "12001010h 8h GS_IMR - GS interrupt control" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:96; pcsx2: pcsx2/GS.h:176 */
PS2_HW_BITS(PS2_GS_BUSDIR_DIR, 0x00000001); /* ps2tek: Privileged GS registers "12001040h 8h BUSDIR - transfer direction" [bits not in ps2tek]; ps2sdk: common/include/gs_privileged.h:57; ps2sdk: ee/libgs/include/libgs.h:1274 */

#ifndef __cplusplus
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#endif

/* ---- Self-test (compile with -DPS2_HW_SELFTEST; -fsyntax-only is enough) ---- */
#ifdef PS2_HW_SELFTEST
#ifdef __cplusplus
#define PS2_HW_ASSERT(cond) static_assert(cond, #cond)
#else
#define PS2_HW_ASSERT(cond) _Static_assert(cond, #cond)
#endif
/* constants are exactly 32 bits wide and unsigned on every host */
PS2_HW_ASSERT(sizeof(PS2_KSEG1_BASE) == 4);
PS2_HW_ASSERT((PS2_KSEG1_BASE >> 31) == 1);
PS2_HW_ASSERT(PS2_KSEG1_BASE > PS2_SCRATCHPAD_BASE);
/* ps2tek DMAC I/O: TAG is bits 16-31 of CHCR, i.e. a 16-bit field in the top half */
PS2_HW_ASSERT((PS2_CHCR_TAG >> 16) == UINT32_C(0xFFFF) && (PS2_CHCR_TAG & 0xFFFF) == 0);
/* timers are a 0x800-stride array (ps2tek: "10000000h + N*800h TN_COUNT") */
PS2_HW_ASSERT(PS2_T1_COUNT == PS2_T0_COUNT + 1 * PS2_TIMER_STRIDE);
PS2_HW_ASSERT(PS2_T2_MODE == PS2_T0_MODE + 2 * PS2_TIMER_STRIDE);
PS2_HW_ASSERT(PS2_T3_COMP == PS2_T0_COMP + 3 * PS2_TIMER_STRIDE);
/* VIF1 block mirrors VIF0 at +0x400 (ps2tek: "10003800h/10003C00h VIFn_STAT") */
PS2_HW_ASSERT(PS2_VIF1_STAT - PS2_VIF0_STAT == 0x400);
PS2_HW_ASSERT(PS2_VIF1_FBRST - PS2_VIF0_FBRST == 0x400);
PS2_HW_ASSERT(PS2_VIF1_ERR - PS2_VIF0_ERR == 0x400);
PS2_HW_ASSERT(PS2_VIF1_ITOP - PS2_VIF0_ITOP == 0x400);
PS2_HW_ASSERT(PS2_VIF1_C3 - PS2_VIF0_C3 == 0x400);
/* DMA channel register offsets */
PS2_HW_ASSERT(PS2_D1_MADR == PS2_D1_CHCR + PS2_DMA_OFS_MADR);
PS2_HW_ASSERT(PS2_D1_QWC == PS2_D1_CHCR + PS2_DMA_OFS_QWC);
PS2_HW_ASSERT(PS2_D1_TADR == PS2_D1_CHCR + PS2_DMA_OFS_TADR);
PS2_HW_ASSERT(PS2_D2_ASR0 == PS2_D2_CHCR + PS2_DMA_OFS_ASR0);
PS2_HW_ASSERT(PS2_D2_ASR1 == PS2_D2_CHCR + PS2_DMA_OFS_ASR1);
PS2_HW_ASSERT(PS2_D8_SADR == PS2_D8_CHCR + PS2_DMA_OFS_SADR);
PS2_HW_ASSERT(PS2_D9_SADR == PS2_D9_CHCR + PS2_DMA_OFS_SADR);
PS2_HW_ASSERT(PS2_D4_CHCR - PS2_D3_CHCR == 0x400);
PS2_HW_ASSERT(PS2_D9_CHCR - PS2_D8_CHCR == 0x400);
/* D_STAT layout: mask field is the status field shifted by 16 */
/* ps2tek D_STAT: status bits 0-9 / 13 / 14 and mask bits 16-25 / 29 / 30 are the same positions + 16 (relation from the doc, not from the header) */
PS2_HW_ASSERT(PS2_D_STAT_CIM == (PS2_D_STAT_CIS << PS2_D_STAT_CIM_SHIFT));
PS2_HW_ASSERT(PS2_D_STAT_SIM == (PS2_D_STAT_SIS << 16));
PS2_HW_ASSERT(PS2_D_STAT_MEIM == (PS2_D_STAT_MEIS << 16));
PS2_HW_ASSERT(PS2_D_STAT_CIS_CH(PS2_DMAC_TO_SPR) == 0x200);
PS2_HW_ASSERT(PS2_D_STAT_CIM_CH(PS2_DMAC_GIF) == 0x40000);
PS2_HW_ASSERT(PS2_D_STAT_CIS_CH(PS2_DMAC_STALL) == PS2_D_STAT_SIS);
PS2_HW_ASSERT(PS2_D_STAT_CIS_CH(PS2_DMAC_MFIFO_EMPTY) == PS2_D_STAT_MEIS);
PS2_HW_ASSERT(PS2_D_STAT_CIS_CH(PS2_DMAC_BUS_ERROR) == PS2_D_STAT_BEIS);
/* field masks agree with their shifts */
PS2_HW_ASSERT(PS2_CHCR_MOD == (UINT32_C(3) << PS2_CHCR_MOD_SHIFT));
PS2_HW_ASSERT(PS2_VIF_STAT_FQC == (UINT32_C(0x1F) << PS2_VIF_STAT_FQC_SHIFT));
PS2_HW_ASSERT(PS2_GIF_STAT_FQC == (UINT32_C(0x1F) << PS2_GIF_STAT_FQC_SHIFT));
PS2_HW_ASSERT(PS2_GIF_STAT_APATH == (UINT32_C(3) << PS2_GIF_STAT_APATH_SHIFT));
PS2_HW_ASSERT(PS2_INTC_BIT(PS2_INTC_VBLANK_S) == 0x4);
PS2_HW_ASSERT(PS2_INTC_BIT(PS2_INTC_VU0WD) == 0x4000);
/* memory windows do not overlap and sit where the map says */
PS2_HW_ASSERT(PS2_VU0_CODE_BASE + 0x4000 == PS2_VU0_DATA_BASE);
PS2_HW_ASSERT(PS2_VU0_DATA_BASE + 0x4000 == PS2_VU1_CODE_BASE);
PS2_HW_ASSERT(PS2_VU1_CODE_BASE + PS2_VU1_CODE_SIZE == PS2_VU1_DATA_BASE);
PS2_HW_ASSERT(PS2_GS_CSR == PS2_GS_PRIV_BASE + 0x1000);
PS2_HW_ASSERT(PS2_GS_SIGLBLID < PS2_GS_PRIV_BASE + PS2_GS_PRIV_SIZE);
PS2_HW_ASSERT(PS2_D_ENABLEW < PS2_EE_IO_BASE + PS2_EE_IO_SIZE);
PS2_HW_ASSERT(PS2_KSEG1(PS2_T2_COUNT) == UINT32_C(0xB0001000));
PS2_HW_ASSERT(PS2_PHYS(PS2_KSEG1(PS2_SIF_SMFLG)) == PS2_SIF_SMFLG);
PS2_HW_ASSERT(PS2_PHYS(PS2_KSEG0_BASE) == 0);
#endif /* PS2_HW_SELFTEST */

#endif /* GT4_HAL_PS2_HW_H */
