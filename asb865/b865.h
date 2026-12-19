struct adsym
{
    char a_str[3]; /* addressing string */
    int a_val;     /* addressing mode value */
};

/*
 * Register table values (admode() return values).
 * The hardware register index is (value - 1).
 */
#define S_A 1
#define S_X 2
#define S_Y 3
#define S_SP 4
#define S_R0 5
#define S_R1 6
#define S_R2 7
#define S_R3 8

/*
 * Addressing types (expr.e_mode values).
 *
 * S_AM + n is hardware addressing mode n, so AMCODE() yields the
 * 4-bit mode field written into the instruction's mode byte.
 * These live in their own range so they can't be confused with the
 * mnemonic types below.
 */
#define S_AM 0x40
#define S_ABS (S_AM + 0)     /* abs          expr / expr        */
#define S_ABSX (S_AM + 1)    /* abs+X        expr,x             */
#define S_ABSY (S_AM + 2)    /* abs+Y        expr,y             */
#define S_ZP (S_AM + 3)      /* zp           *expr              */
#define S_ZPX (S_AM + 4)     /* zp+X         *expr,x            */
#define S_ZPY (S_AM + 5)     /* zp+Y         *expr,y            */
#define S_IMMED (S_AM + 6)   /* immediate    #expr              */
#define S_DINDX (S_AM + 7)   /* (zp+X)       [zp,x]             */
#define S_DINDY (S_AM + 8)   /* (zp+Y)       [zp,y]             */
#define S_INDX (S_AM + 9)    /* (zp)+X       [zp],x             */
#define S_INDY (S_AM + 10)   /* (zp)+Y       [zp],y             */
#define S_IND (S_AM + 11)    /* (zp)         [zp]               */
/*      illegal (S_AM + 12)                                     */
#define S_SP_IMM (S_AM + 13) /* sp+i         (sp+#n) / (sp)     */
#define S_SP_X (S_AM + 14)   /* sp+X         (sp,x)             */
#define S_SP_Y (S_AM + 15)   /* sp+Y         (sp,y)             */
#define S_REG 0x60           /* register operand                */

#define AMCODE(m) ((m) - S_AM)

/*
 * Mnemonic types (mne.m_type values).
 * Must not overlap the ASxxxx directive types (S_xxx in asxxxx.h, <= 35).
 */
#define S_2ROP 50  /* op  rd rs                                   */
#define S_1ROP 51  /* op  r                                       */
#define S_BRA 52   /* bxx addr   (m_flag = status flag mask)      */
#define S_INH 53   /* op                                          */
#define S_JMP 54   /* op  addr                                    */
#define S_MOV 55   /* mov dst src                                 */
#define S_B865 56  /* .b865 (no-op)                               */
#define S_ARITH 57 /* add/sub: rd rs, or rd mem (m_flag = mem op) */

/* b865adr.c */
extern struct adsym regs[];
extern int addr(struct expr *esp);
extern int admode(struct adsym *sp);
extern int srch(char *str);

/* b865mch.c */
extern struct area *zpg;
extern VOID machine(struct mne *mp);
extern VOID minit(void);
