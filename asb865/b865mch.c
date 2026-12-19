#include "asxxxx.h"
#include "b865.h"

char *cpu = "Breadboard 865";
char *dsft = "asm";

struct area *zpg;

/*
 * Output a 1-byte zero-page address (zp modes and indirect pointers).
 * Constants get the assembler's page-0 range check (R_PAG0).
 * Relocatable values use R_NORM: sdld only range-checks R_PAG0 for
 * GB/Z80 and otherwise subtracts the .setdp base, so R_PAG0 would be
 * wrong at link time.  Instead, a local symbol is checked to live in a
 * PAG (or ABS) area.
 */
static VOID
outzp(struct expr *esp)
{
    if (esp->e_flag == 0 && esp->e_base.e_ap == NULL)
    {
        outrb(esp, R_PAG0);
        return;
    }
    if (pass == 2 && esp->e_flag == 0 && esp->e_base.e_ap != NULL &&
        !(esp->e_base.e_ap->a_flag & (A_PAG | A_ABS)))
    {
        xerr('d', "Zero page operand must be in a PAG or ABS area.");
    }
    outrb(esp, R_NORM);
}

/*
 * Output the operand bytes that follow an addressing-mode byte.
 */
static VOID
outAddr(struct expr *esp, int mode)
{
    switch (mode)
    {
    case S_REG:
    case S_SP_X:
    case S_SP_Y:
        break; /* no operand bytes */

    case S_ABS:
    case S_ABSX:
    case S_ABSY:
        outrw(esp, R_NORM); /* 16-bit address, little-endian */
        break;

    case S_ZP:
    case S_ZPX:
    case S_ZPY:
    case S_DINDX:
    case S_DINDY:
    case S_INDX:
    case S_INDY:
    case S_IND:
        outzp(esp);
        break;

    case S_IMMED:
    case S_SP_IMM:
    default:
        outrb(esp, R_NORM); /* 8-bit value; #<sym / #>sym via e_rlcf */
        break;
    }
}

/*
 * Process a machine op.
 */
VOID machine(struct mne *mp)
{
    int op;
    struct expr e1, e2;
    int v1, v2;

    clrexpr(&e1);
    clrexpr(&e2);
    op = (int)mp->m_valu;
    switch (mp->m_type)
    {
    case S_MOV:
        /* mov dst src */
        v1 = addr(&e1);
        v2 = addr(&e2);
        if (v1 == S_IMMED)
        {
            xerr('a', "The destination can't be immediate.");
            break;
        }
        if (v1 == S_REG && v2 == S_REG)
        {
            /* MOV R,R: source register in the opcode byte */
            outab(0x01 | (e2.e_addr << 5));
            outab(e1.e_addr);
        }
        else if (v1 == S_REG)
        {
            /* MOV R,A: load register */
            outab(0x02 | (e1.e_addr << 5));
            outab(AMCODE(v2));
            outAddr(&e2, v2);
        }
        else if (v2 == S_REG)
        {
            /* MOV A,R: store register */
            outab(0x04 | (e2.e_addr << 5));
            outab(AMCODE(v1));
            outAddr(&e1, v1);
        }
        else
        {
            /* MOV A,A: low nibble = source mode, high nibble = destination.
             * The CPU resolves the source first, so its bytes come first. */
            outab(0x03);
            outab(AMCODE(v2) | (AMCODE(v1) << 4));
            outAddr(&e2, v2);
            outAddr(&e1, v1);
        }
        break;

    case S_ARITH:
        /* add/sub rd rs  -> ADD/SUB R,R
         * add/sub rd mem -> ADD/SUB R,A (m_flag holds that opcode) */
        v1 = addr(&e1);
        v2 = addr(&e2);
        if (v1 != S_REG)
        {
            xerr('a', "The first operand must be a register.");
            break;
        }
        if (v2 == S_REG)
        {
            outab(op | (e1.e_addr << 5));
            outab(e2.e_addr);
        }
        else
        {
            outab((int)mp->m_flag | (e1.e_addr << 5));
            outab(AMCODE(v2));
            outAddr(&e2, v2);
        }
        break;

    case S_2ROP:
        v1 = addr(&e1);
        v2 = addr(&e2);
        if (v1 != S_REG || v2 != S_REG)
        {
            xerr('a', "Both operands must be registers.");
            break;
        }
        outab(op | (e1.e_addr << 5));
        outab(e2.e_addr);
        break;

    case S_1ROP:
        if (addr(&e1) != S_REG)
        {
            xerr('a', "The operand must be a register.");
            break;
        }
        outab(op | (e1.e_addr << 5));
        break;

    case S_JMP:
        expr(&e1, 0);
        outab(op);
        outrw(&e1, R_NORM);
        break;

    case S_BRA:
        /* BRH flags,addr : 0x05 | flags << 5, flags = C | Z<<1 | N<<2 */
        expr(&e1, 0);
        if (mp->m_flag == 0)
        {
            xerr('a', "The CPU can only branch when a flag is set;"
                      " use the inverse branch around a jmp.");
            break;
        }
        outab(op | ((int)mp->m_flag << 5));
        outrw(&e1, R_NORM);
        break;

    case S_INH:
        outab(op);
        break;

    case S_B865:
        break;

    default:
        break;
    }
}

/*
 * Machine dependent initialization
 */
VOID minit()
{
    /*
     * Byte Order
     */
    hilo = 0;

    /*
     * Address Space
     */
    exprmasks(2);

    /*
     * Zero Page Area Pointer
     */
    zpg = NULL;
}
