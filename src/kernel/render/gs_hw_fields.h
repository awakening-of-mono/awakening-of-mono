#pragma once

#include <cstdint>

#include "gs_psm.h"

namespace kernel {
namespace gsp1 {

// GS register numbers (GS User's Manual, A+D address field).
enum : uint8_t {
    R_PRIM = 0x00,
    R_RGBAQ = 0x01,
    R_ST = 0x02,
    R_UV = 0x03,
    R_XYZF2 = 0x04,
    R_XYZ2 = 0x05,
    R_TEX0_1 = 0x06,
    R_TEX0_2 = 0x07,
    R_CLAMP_1 = 0x08,
    R_CLAMP_2 = 0x09,
    R_FOG = 0x0A,
    R_XYZF3 = 0x0C,
    R_XYZ3 = 0x0D,
    R_XYOFFSET_1 = 0x18,
    R_XYOFFSET_2 = 0x19,
    R_FOGCOL = 0x3D,
    R_PRMODECONT = 0x1A,
    R_PRMODE = 0x1B,
    R_SCISSOR_1 = 0x40,
    R_SCISSOR_2 = 0x41,
    R_ALPHA_1 = 0x42,
    R_ALPHA_2 = 0x43,
    R_TEST_1 = 0x47,
    R_TEST_2 = 0x48,
    R_PABE = 0x49,
    R_FBA_1 = 0x4A,
    R_FBA_2 = 0x4B,
    R_FRAME_1 = 0x4C,
    R_FRAME_2 = 0x4D,
    R_ZBUF_1 = 0x4E,
    R_ZBUF_2 = 0x4F,
    R_TEX2_1 = 0x16,
    R_TEX2_2 = 0x17,
    R_TEXA = 0x3B,
    R_BITBLTBUF = 0x50,
    R_TRXPOS = 0x51,
    R_TRXREG = 0x52,
    R_TRXDIR = 0x53,
    R_HWREG = 0x54,
    R_TEX1_1 = 0x14,
    R_TEX1_2 = 0x15,
    R_TEXCLUT = 0x1C,
    R_SCANMSK = 0x22,
    R_MIPTBP1_1 = 0x34,
    R_MIPTBP1_2 = 0x35,
    R_MIPTBP2_1 = 0x36,
    R_MIPTBP2_2 = 0x37,
    R_TEXFLUSH = 0x3F,
    R_DIMX = 0x44,
    R_DTHE = 0x45,
    R_COLCLAMP = 0x46,
    R_SIGNAL = 0x60,
    R_FINISH = 0x61,
    R_LABEL = 0x62,
};

enum PrimType : uint8_t { P_POINT = 0, P_LINE, P_LINESTRIP, P_TRI, P_TRISTRIP, P_TRIFAN, P_SPRITE };

// TEST_1/TEST_2 fields: ATST (alpha test method), AFAIL (what an alpha-test failure writes), ZTST.
enum : uint32_t {
    ATST_NEVER = 0,
    ATST_ALWAYS = 1,
    ATST_LESS = 2,
    ATST_LEQUAL = 3,
    ATST_EQUAL = 4,
    ATST_GEQUAL = 5,
    ATST_GREATER = 6,
    ATST_NOTEQUAL = 7,
};
enum : uint32_t { AFAIL_KEEP = 0, AFAIL_FB_ONLY = 1, AFAIL_ZB_ONLY = 2, AFAIL_RGB_ONLY = 3 };
enum : uint32_t { ZTST_NEVER = 0, ZTST_ALWAYS = 1, ZTST_GEQUAL = 2, ZTST_GREATER = 3 };

// GIFtag FLG, and the PACKED-mode register descriptors (REGS nibbles) this interpreter decodes itself.
enum : uint32_t { FLG_PACKED = 0, FLG_REGLIST = 1, FLG_IMAGE = 2 };
enum : uint8_t {
    PK_PRIM = 0x0,
    PK_RGBAQ = 0x1,
    PK_ST = 0x2,
    PK_UV = 0x3,
    PK_XYZF2 = 0x4,
    PK_XYZ2 = 0x5,
    PK_FOG = 0xA,
    PK_AD = 0xE,  // A+D
    PK_NOP = 0xF,
};

// VIFcode CMD values (bit 7, the interrupt bit, masked off).
enum : uint8_t {
    VIF_NOP = 0x00,
    VIF_STCYCL = 0x01,
    VIF_OFFSET = 0x02,
    VIF_BASE = 0x03,
    VIF_ITOP = 0x04,
    VIF_STMOD = 0x05,
    VIF_MSKPATH3 = 0x06,
    VIF_MARK = 0x07,
    VIF_FLUSHE = 0x10,
    VIF_FLUSH = 0x11,
    VIF_FLUSHA = 0x13,
    VIF_MSCAL = 0x14,
    VIF_MSCALF = 0x15,
    VIF_MSCNT = 0x17,
    VIF_STMASK = 0x20,
    VIF_STROW = 0x30,
    VIF_STCOL = 0x31,
    VIF_MPG = 0x4A,
    VIF_DIRECT = 0x50,
    VIF_DIRECTHL = 0x51,
};

// DMAtag ID field (source chain).
enum : uint32_t {
    DMA_REFE = 0,
    DMA_CNT = 1,
    DMA_NEXT = 2,
    DMA_REF = 3,
    DMA_REFS = 4,
    DMA_CALL = 5,
    DMA_RET = 6,
    DMA_END = 7,
};

// GIFtag (GS User's Manual): NLOOP bits 0..14, EOP 15, PRE 46, PRIM 47..57, FLG 58..59, NREG 60..63; REGS holds
// 4-bit register descriptors. The register address of an A+D qword is its upper half's low byte.
inline constexpr uint64_t GIFTAG_NLOOP_MASK = 0x7FFF;
inline constexpr int GIFTAG_EOP_SHIFT = 15;
inline constexpr int GIFTAG_PRE_SHIFT = 46;
inline constexpr int GIFTAG_PRIM_SHIFT = 47;
inline constexpr uint64_t GIFTAG_PRIM_MASK = 0x7FF;
inline constexpr int GIFTAG_FLG_SHIFT = 58;
inline constexpr uint64_t GIFTAG_FLG_MASK = 0x3;
inline constexpr int GIFTAG_NREG_SHIFT = 60;
inline constexpr uint64_t GIFTAG_NREG_MASK = 0xF;
inline constexpr uint64_t GIFTAG_REGS_DESC_MASK = 0xF;
inline constexpr uint64_t GIF_AD_ADDR_MASK = 0xFF;
inline constexpr uint64_t GIFTAG_EOP = 0x8000;
inline constexpr uint64_t GIFTAG_PRE = 0x400000000000;

// GS register fields (GS User's Manual). PRIM: PRIM 0..2, IIP 3, TME 4, FGE 5, ABE 6, AA1 7, FST 8, CTXT 9, FIX 10;
// PRMODE holds the same attribute bits. UV: U 0..13, V 16..29. XYZF2: Z 32..55. XYOFFSET: OFX 0..15, OFY 32..47.
// TEX0: TBP0 0..13, TBW 14..19, PSM 20..25, TW 26..29, TH 30..33, CPSM 51..54, CSA 56..60. FRAME: FBP 0..8,
// FBW 16..21. SCISSOR: SCAX0 0..10, SCAX1 16..26, SCAY0 32..42, SCAY1 48..58. TEST: ATE 0, ATST 1..3, AREF 4..11,
// AFAIL 12..13, DATE 14, DATM 15, ZTE 16, ZTST 17..18. ALPHA: FIX 32..39.
// TEXA: TA0 0..7, AEM 15, TA1 32..39.
inline constexpr uint64_t PRIM_TYPE_MASK = 0x7;
inline constexpr uint64_t PRIM_IIP = 0x8;
inline constexpr uint64_t PRIM_TME = 0x10;
inline constexpr uint64_t PRIM_FGE = 0x20;
inline constexpr uint64_t PRIM_ABE = 0x40;
inline constexpr uint64_t PRIM_AA1 = 0x80;
inline constexpr uint64_t PRIM_FST = 0x100;
inline constexpr uint64_t PRIM_CTXT = 0x200;
inline constexpr uint64_t PRIM_FIX = 0x400;
inline constexpr uint64_t PRIM_ATTR_MASK = 0x7F8;
inline constexpr uint64_t PRIM_MASK = 0x7FF;
inline constexpr uint64_t UV_COORD_MASK = 0x3FFF;
inline constexpr int UV_V_SHIFT = 16;
inline constexpr int XYZ_Z_SHIFT = 32;
inline constexpr uint64_t XYZF_Z_MASK = 0xFFFFFF;
inline constexpr uint64_t XYOFFSET_MASK = 0xFFFF;
inline constexpr int XYOFFSET_OFY_SHIFT = 32;
inline constexpr uint64_t TEX0_TBP0_MASK = 0x3FFF;
inline constexpr int TEX0_TBW_SHIFT = 14;
inline constexpr uint64_t TEX0_TBW_MASK = 0x3F;
inline constexpr int TEX0_PSM_SHIFT = 20;
inline constexpr uint64_t TEX0_PSM_MASK = 0x3F;
inline constexpr int TEX0_TW_SHIFT = 26;
inline constexpr int TEX0_TH_SHIFT = 30;
inline constexpr uint64_t TEX0_TWH_MASK = 0xF;
inline constexpr int TEX0_CPSM_SHIFT = 51;
inline constexpr uint64_t TEX0_CPSM_MASK = 0xF;
inline constexpr int TEX0_CSA_SHIFT = 56;
inline constexpr uint64_t TEX0_CSA_MASK = 0x1F;
inline constexpr uint64_t FRAME_FBP_MASK = 0x1FF;
inline constexpr int FRAME_FBW_SHIFT = 16;
inline constexpr uint64_t FRAME_FBW_MASK = 0x3F;
inline constexpr uint64_t SCISSOR_MASK = 0x7FF;
inline constexpr int SCISSOR_SCAX1_SHIFT = 16;
inline constexpr int SCISSOR_SCAY0_SHIFT = 32;
inline constexpr int SCISSOR_SCAY1_SHIFT = 48;
inline constexpr int TEST_ATST_SHIFT = 1;
inline constexpr uint64_t TEST_ATST_MASK = 0x7;
inline constexpr int TEST_AREF_SHIFT = 4;
inline constexpr uint64_t TEST_AREF_MASK = 0xFF;
inline constexpr int TEST_AFAIL_SHIFT = 12;
inline constexpr uint64_t TEST_AFAIL_MASK = 0x3;
inline constexpr uint64_t TEST_ATE = 0x1;
inline constexpr uint64_t TEST_DATE = 0x4000;
inline constexpr uint64_t TEST_DATM = 0x8000;
inline constexpr uint64_t TEST_ZTE = 0x10000;
inline constexpr int TEST_ZTST_SHIFT = 17;
inline constexpr int ALPHA_FIX_SHIFT = 32;
inline constexpr uint64_t ALPHA_FIX_MASK = 0xFF;
inline constexpr uint64_t TEXA_TA0_MASK = 0xFF;
inline constexpr int TEXA_AEM_SHIFT = 15;
inline constexpr uint64_t TEXA_AEM = 0x8000;
inline constexpr uint64_t TEXA_TA1 = 0xFF00000000;
inline constexpr uint64_t TEXA_TA1_MASK = 0xFF;
inline constexpr uint64_t TEX0_CBP_MASK = 0x3FFF;

// BITBLTBUF: SBP 0..13, SBW 16..21, SPSM 24..29, DBP 32..45, DBW 48..53, DPSM 56..61. TRXPOS: SSAX 0..10,
// SSAY 16..26, DSAX 32..42, DSAY 48..58, DIR 59..60. TRXREG: RRW 0..11, RRH 32..43.
inline constexpr uint64_t BITBLTBUF_BP_MASK = 0x3FFF;
inline constexpr uint64_t BITBLTBUF_BW_MASK = 0x3F;
inline constexpr uint64_t BITBLTBUF_PSM_MASK = 0x3F;
inline constexpr int BITBLTBUF_SBW_SHIFT = 16;
inline constexpr int BITBLTBUF_SPSM_SHIFT = 24;
inline constexpr int BITBLTBUF_DBP_SHIFT = 32;
inline constexpr int BITBLTBUF_DBW_SHIFT = 48;
inline constexpr int BITBLTBUF_DPSM_SHIFT = 56;
inline constexpr uint64_t TRXPOS_COORD_MASK = 0x7FF;
inline constexpr int TRXPOS_SSAY_SHIFT = 16;
inline constexpr int TRXPOS_DSAX_SHIFT = 32;
inline constexpr int TRXPOS_DSAY_SHIFT = 48;
inline constexpr int TRXPOS_DIR_SHIFT = 59;
inline constexpr uint64_t TRXREG_MASK = 0xFFF;
inline constexpr int TRXREG_RRH_SHIFT = 32;
inline constexpr uint64_t FRAME_PSM_MASK = 0x3F;
inline constexpr uint64_t ZBUF_ZBP_MASK = 0x1FF;

// DISPLAY1/2 (privileged): DX 0..11, DY 12..22, MAGH 23..26, MAGV 27..28, DW 32..43, DH 44..54. DISPFB1/2: FBP 0..8,
// FBW 9..14, PSM 15..19, DBX 32..42, DBY 43..53.
inline constexpr uint64_t DISPLAY_DX_MASK = 0xFFF;
inline constexpr int DISPLAY_DY_SHIFT = 12;
inline constexpr uint64_t DISPLAY_DY_MASK = 0x7FF;
inline constexpr int DISPLAY_MAGH_SHIFT = 23;
inline constexpr int DISPLAY_DW_SHIFT = 32;
inline constexpr uint64_t DISPLAY_DW_MASK = 0xFFF;
inline constexpr int DISPLAY_DH_SHIFT = 44;
inline constexpr uint64_t DISPLAY_DH_MASK = 0x7FF;
inline constexpr int DISPFB_FBW_SHIFT = 9;
inline constexpr int DISPFB_PSM_SHIFT = 15;
inline constexpr int TEXA_TA1_SHIFT = 32;

// ALPHA: A 0..1, B 2..3, C 4..5, D 6..7, output (A - B) * C + D. A, B and D select Cs, Cd or 0; C selects As, Ad
// or FIX.
inline constexpr int ALPHA_A_SHIFT = 0;
inline constexpr int ALPHA_B_SHIFT = 2;
inline constexpr int ALPHA_C_SHIFT = 4;
inline constexpr int ALPHA_D_SHIFT = 6;
enum : int { ALPHA_CS = 0, ALPHA_CD = 1, ALPHA_ZERO = 2 };
enum : int { ALPHA_AS = 0, ALPHA_AD = 1, ALPHA_FIX = 2 };

// RGBAQ: R 0..7, G 8..15, B 16..23, A 24..31, Q 32..63 (float). XYZ2/XYZF2: X 0..15, Y 16..31 (12.4 fixed point),
// F 56..63. FRAME: PSM 24..29, FBMSK 32..63. ZBUF: ZBP 0..8, PSM 24..27, ZMSK 32. TEX0: TCC 34, TFX 35..36,
// CBP 37..50, CSM 55, CLD 61..63. TEX1: LCM 0, MXL 2..4, MMAG 5, MMIN 6..8, MTBA 9, L 19..20, K 32..43.
inline constexpr int RGBAQ_G_SHIFT = 8;
inline constexpr int RGBAQ_B_SHIFT = 16;
inline constexpr int RGBAQ_A_SHIFT = 24;
inline constexpr int RGBAQ_Q_SHIFT = 32;
inline constexpr int XYZ_Y_SHIFT = 16;
inline constexpr int XYZF_F_SHIFT = 56;
inline constexpr int FRAME_PSM_SHIFT = 24;
inline constexpr int FRAME_FBMSK_SHIFT = 32;
inline constexpr int ZBUF_PSM_SHIFT = 24;
inline constexpr int ZBUF_ZMSK_SHIFT = 32;
inline constexpr int TEX0_TCC_SHIFT = 34;
inline constexpr int TEX0_TFX_SHIFT = 35;
inline constexpr int TEX0_CBP_SHIFT = 37;
inline constexpr int TEX0_CSM_SHIFT = 55;
inline constexpr int TEX0_CLD_SHIFT = 61;
inline constexpr int TEX1_MXL_SHIFT = 2;
inline constexpr int TEX1_MMAG_SHIFT = 5;
inline constexpr int TEX1_MMIN_SHIFT = 6;
inline constexpr int TEX1_MTBA_SHIFT = 9;
inline constexpr int TEX1_L_SHIFT = 19;
inline constexpr int TEX1_K_SHIFT = 32;
inline constexpr uint64_t TEX1_K_MASK = 0xFFF;
// CLAMP: WMS 0..1, WMT 2..3, MINU 4..13, MAXU 14..23, MINV 24..33, MAXV 34..43.
inline constexpr int CLAMP_WMT_SHIFT = 2;
inline constexpr int CLAMP_MINU_SHIFT = 4;
inline constexpr int CLAMP_MAXU_SHIFT = 14;
inline constexpr int CLAMP_MINV_SHIFT = 24;
inline constexpr int CLAMP_MAXV_SHIFT = 34;
enum : int { CLAMP_REPEAT = 0, CLAMP_CLAMP = 1, CLAMP_REGION_CLAMP = 2, CLAMP_REGION_REPEAT = 3 };
enum : int {
    TEX1_NEAREST = 0,
    TEX1_LINEAR = 1,
    TEX1_NEAREST_MIPMAP_NEAREST = 2,
    TEX1_NEAREST_MIPMAP_LINEAR = 3,
    TEX1_LINEAR_MIPMAP_NEAREST = 4,
    TEX1_LINEAR_MIPMAP_LINEAR = 5,
};

// VIFcode (EE User's Manual): IMMEDIATE 0..15, NUM 16..23, CMD 24..30 (bit 31 the interrupt bit). UNPACK is CMD
// 0x60..0x7F: m bit 4, vn 2..3, vl 0..1; its IMMEDIATE: ADDR 0..9, USN 14, FLG 15 (add TOPS).
inline constexpr uint32_t VIFCODE_IMM_MASK = 0xFFFF;
inline constexpr int VIFCODE_NUM_SHIFT = 16;
inline constexpr uint32_t VIFCODE_NUM_MASK = 0xFF;
inline constexpr int VIFCODE_CMD_SHIFT = 24;
inline constexpr uint32_t VIFCODE_CMD_MASK = 0x7F;
inline constexpr uint32_t VIF_UNPACK = 0x60;
inline constexpr uint32_t VIF_UNPACK_M = 0x10;
inline constexpr int VIF_UNPACK_VN_SHIFT = 2;
inline constexpr uint32_t VIF_UNPACK_VNVL_MASK = 0x3;
inline constexpr uint32_t VIF_UNPACK_FORMAT_MASK = 0xF;
inline constexpr uint32_t VIF_UNPACK_ADDR_MASK = 0x3FF;
inline constexpr int VIF_UNPACK_USN_SHIFT = 14;
inline constexpr uint32_t VIF_UNPACK_FLG = 0x8000;
inline constexpr uint32_t VIFCODE_I = 0x80000000;
// UNPACK CMD by format: S, V2, V3, V4 (vn 0..3) times 32, 16, 8 bits (vl 0..2), plus V4-5.
enum : uint32_t {
    VIF_UNPACK_S_32 = 0x60,
    VIF_UNPACK_S_16 = 0x61,
    VIF_UNPACK_S_8 = 0x62,
    VIF_UNPACK_V2_32 = 0x64,
    VIF_UNPACK_V2_16 = 0x65,
    VIF_UNPACK_V2_8 = 0x66,
    VIF_UNPACK_V3_32 = 0x68,
    VIF_UNPACK_V3_16 = 0x69,
    VIF_UNPACK_V3_8 = 0x6A,
    VIF_UNPACK_V4_32 = 0x6C,
    VIF_UNPACK_V4_16 = 0x6D,
    VIF_UNPACK_V4_8 = 0x6E,
    VIF_UNPACK_V4_5 = 0x6F,
};

// DMAtag (EE User's Manual, source chain): QWC 0..15, ID 28..30, ADDR 32..62 (qword aligned).
inline constexpr uint64_t DMATAG_QWC_MASK = 0xFFFF;
inline constexpr int DMATAG_ID_SHIFT = 28;
inline constexpr uint64_t DMATAG_ID_MASK = 0x7;
inline constexpr int DMATAG_ADDR_SHIFT = 32;
inline constexpr uint64_t DMATAG_ADDR_MASK = 0x7FFFFFF0;

}  // namespace gsp1
}  // namespace kernel
