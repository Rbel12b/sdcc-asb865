#include "asxxxx.h"
#include "b865.h"

/*
 * Operand syntax (operands are separated by whitespace):
 *
 *      r                   register (a x y sp r0 r1 r2 r3)
 *      #expr               immediate              (mode 6)
 *      expr                absolute               (mode 0)
 *      expr,x  expr,y      absolute indexed       (mode 1, 2)
 *      *expr               zero page              (mode 3)
 *      *expr,x *expr,y     zero page indexed      (mode 4, 5)
 *      [zp,x]  [zp,y]      pre-indexed indirect   (mode 7, 8)
 *      [zp],x  [zp],y      post-indexed indirect  (mode 9, 10)
 *      [zp]                indirect               (mode 11)
 *      (sp+#n) (sp)        stack + immediate      (mode 13)
 *      (sp,x)  (sp,y)      stack + index          (mode 14, 15)
 *
 * An operand ends at the first space or tab that is not inside
 * ( ) or [ ], or at ';' / end of line.  The operand is copied into
 * a private buffer and parsed there, so the source line is never
 * modified and expr() can't run into the next operand.
 */

/*
 * Parse ",x" / ",y" after a comma has been read.
 * Returns xmode for X, ymode for Y; flags an error otherwise.
 */
static int
index_reg(int xmode, int ymode)
{
    switch (admode(regs))
    {
    case S_X:
        return xmode;
    case S_Y:
        return ymode;
    default:
        xerr('a', "Only X or Y can be used as an index register.");
        return xmode;
    }
}

/*
 * Expect the closing delimiter c.
 */
static void
expect(int c)
{
    if (getnb() != c)
    {
        qerr();
    }
}

/*
 * Parse one operand starting at ip (which points into the private
 * operand buffer).
 */
static int
parse_operand(struct expr *esp)
{
    int c, zp, mode;
    char *p;

    if ((c = admode(regs)))
    {
        esp->e_addr = c - 1;
        esp->e_mode = S_REG;
        return S_REG;
    }

    switch (c = getnb())
    {
    case '#':
        expr(esp, 0);
        esp->e_mode = S_IMMED;
        break;

    case '[':
        if ((c = getnb()) != '*')
        {
            unget(c);
        }
        expr(esp, 0);
        c = getnb();
        if (c == ',')
        {
            /* [zp,x] / [zp,y] : index inside brackets = pre-indexed */
            esp->e_mode = index_reg(S_DINDX, S_DINDY);
            expect(']');
        }
        else if (c == ']')
        {
            if ((c = getnb()) == ',')
            {
                /* [zp],x / [zp],y : index after brackets = post-indexed */
                esp->e_mode = index_reg(S_INDX, S_INDY);
            }
            else
            {
                unget(c);
                esp->e_mode = S_IND;
            }
        }
        else
        {
            qerr();
            esp->e_mode = S_IND;
        }
        break;

    case '(':
        p = ip;
        if (admode(regs) == S_SP)
        {
            mode = S_SP_IMM;
            switch (c = getnb())
            {
            case ')':
                /* (sp) == (sp+#0); esp is still the cleared constant 0 */
                esp->e_mode = mode;
                return mode;
            case ',':
                mode = index_reg(S_SP_X, S_SP_Y);
                break;
            case '+':
                if (getnb() == '#')
                {
                    expr(esp, 0);
                }
                else
                {
                    xerr('a', "Stack offset must be immediate: (sp+#n).");
                }
                break;
            default:
                xerr('a', "Use (sp), (sp+#n), (sp,x) or (sp,y).");
                break;
            }
            expect(')');
            esp->e_mode = mode;
            break;
        }
        /* not a stack operand: parenthesised absolute expression */
        ip = p;
        unget(c); /* back to '(' so expr() sees the parenthesis */
        c = 0;    /* ...and make the unget() below a no-op */
        /* FALLTHROUGH */

    default:
        zp = (c == '*');
        if (!zp)
        {
            unget(c);
        }
        expr(esp, 0); /* note: expr() overwrites e_mode, so set it after */
        if ((c = getnb()) == ',')
        {
            esp->e_mode = zp ? index_reg(S_ZPX, S_ZPY) : index_reg(S_ABSX, S_ABSY);
        }
        else
        {
            unget(c);
            esp->e_mode = zp ? S_ZP : S_ABS;
        }
        break;
    }
    return esp->e_mode;
}

int
addr(struct expr *esp)
{
    /* opbuf[0] is a guard so unget() at the operand start stays in bounds */
    static char opbuf[NINPUT + 2];
    char *start, *end, *q;
    int c, depth, mode;

    /* skip leading whitespace */
    c = getnb();
    unget(c);
    start = ip;

    /* find the end of the operand without modifying the line */
    depth = 0;
    for (end = start; *end; end++)
    {
        c = *end;
        if (c == '\'' && end[1])
        {
            end++; /* character constant: next char is literal */
            continue;
        }
        if (c == '(' || c == '[')
        {
            depth++;
        }
        else if ((c == ')' || c == ']') && depth > 0)
        {
            depth--;
        }
        else if (depth == 0 && (c == ' ' || c == '\t' || c == ';'))
        {
            break;
        }
    }

    /* copy it out; normalise "<#expr" / ">#expr" to "#<expr" / "#>expr" */
    q = opbuf;
    *q++ = ' ';
    memcpy(q, start, end - start);
    q[end - start] = '\0';
    if ((q[0] == '<' || q[0] == '>') && q[1] == '#')
    {
        q[1] = q[0];
        q[0] = '#';
    }

    ip = q;
    if (*ip == '\0')
    {
        qerr(); /* missing operand */
        esp->e_mode = S_ABS;
        mode = S_ABS;
    }
    else
    {
        mode = parse_operand(esp);
        if (more())
        {
            qerr(); /* trailing junk inside the operand */
        }
    }

    ip = end;
    return mode;
}

/*
 * When building a table that has variations of a common
 * symbol always start with the most complex symbol first.
 * for example if x, x+, and x++ are in the same table
 * the order should be x++, x+, and then x.  The search
 * order is then most to least complex.
 */

/*
 * When searching symbol tables that contain characters
 * not of type LTR16, eg with '-' or '+', always search
 * the more complex symbol tables first. For example:
 * searching for x+ will match the first part of x++,
 * a false match if the table with x+ is searched
 * before the table with x++.
 */

/*
 * Enter admode() to search a specific addressing mode table
 * for a match. Return the addressing value on a match or
 * zero for no match.
 */
int admode(struct adsym *sp)
{
    char *ptr;
    int i;
    char *ips;

    ips = ip;
    unget(getnb());

    i = 0;
    while (*(ptr = &sp[i].a_str[0]))
    {
        if (srch(ptr))
        {
            return (sp[i].a_val);
        }
        i++;
    }
    ip = ips;
    return (0);
}

/*
 *      srch --- does string match ?
 */
int srch(char *str)
{
    char *ptr;
    ptr = ip;

    while (*ptr && *str)
    {
        if (ccase[*ptr & 0x007F] != ccase[*str & 0x007F])
            break;
        ptr++;
        str++;
    }
    if (ccase[*ptr & 0x007F] == ccase[*str & 0x007F])
    {
        ip = ptr;
        return (1);
    }

    if (!*str)
        if (!(ctype[*ptr & 0x007F] & LTR16))
        {
            ip = ptr;
            return (1);
        }
    return (0);
}

struct adsym regs[] = {/* registers */
    {"a", S_A},
    {"x", S_X},
    {"y", S_Y},
    {"sp", S_SP},
    {"r0", S_R0},
    {"r1", S_R1},
    {"r2", S_R2},
    {"r3", S_R3},
    {"", 0x00},
};
