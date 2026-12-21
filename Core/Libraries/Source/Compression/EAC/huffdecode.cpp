/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Copyright (C) Electronic Arts Canada Inc. 1995-2002.  All rights reserved.

#ifndef __HUFREAD
#define __HUFREAD 1

#include <string.h>
#include "codex.h"
#include "huffcodex.h"

#if defined(_MSC_VER)
#pragma warning(push,1)
#endif

/****************************************************************/
/*  Internal Functions                                          */
/****************************************************************/

// TheSuperHackers @bugfix lucasduffey 20/12/2026 Decode Huff data without reading or writing past the given buffers.
// The original decoder trusted the code tables, the counts and the run lengths in the data, read past the end of the
// input and wrote past dest. This decoder reads the same bit stream but checks every read, write and table index.

#define HUFF_MAXCODEBITS 16     /* longest code a table may describe (the encoder makes at most 15) */
#define HUFF_MAXNUMBITS  30     /* longest number field that fits in 31 bits */

struct HuffBitReader
{
    const unsigned char *s;     /* next byte to load */
    const unsigned char *send;  /* end of the input */
    unsigned int         bits;  /* unread bits, left justified */
    int                  nbits; /* number of loaded bits in bits */
    int                  pad;   /* number of zero bits loaded from past the end of the input */
};

/* Load bytes until at least 25 bits are loaded. Past the end of the input load zero bits and count them. */
static void HUFF_fill(struct HuffBitReader *br)
{
    while (br->nbits <= 24)
    {
        unsigned int byte = 0;
        if (br->s < br->send)
            byte = *br->s++;
        else
            br->pad += 8;
        br->bits |= byte << (24 - br->nbits);
        br->nbits += 8;
    }
}

/* Drop n (1..16) loaded bits. Fails if that used a bit from past the end of the input. */
static bool HUFF_skipbits(struct HuffBitReader *br, int n)
{
    br->bits <<= n;
    br->nbits -= n;
    return br->nbits >= br->pad;
}

/* Read n (1..16) bits. */
static bool HUFF_getbits(struct HuffBitReader *br, int n, unsigned int *v)
{
    HUFF_fill(br);
    *v = br->bits >> (32 - n);
    return HUFF_skipbits(br, n);
}

/* Read a number in the same format as the original SQgetnum macro. */
static bool HUFF_getnum(struct HuffBitReader *br, unsigned int *num)
{
    unsigned int v;
    unsigned int v1;
    unsigned int top;
    int          n;

    HUFF_fill(br);
    top = br->bits >> 16;
    if (top & 0x8000)                   /* 1xx: 0..3 */
    {
        if (!HUFF_getbits(br, 3, &v))
            return false;
        *num = v - 4;
        return true;
    }

    if (top)                            /* k zeros and a one in the next 16 bits: n = k+2 */
    {
        n = 2;
        do
        {
            top <<= 1;
            ++n;
        }
        while (!(top & 0x8000));
        if (!HUFF_skipbits(br, n-1))
            return false;
    }
    else                                /* k >= 16 zeros, read one bit at a time: n = k+3 */
    {
        n = 2;
        do
        {
            ++n;
            if (n > HUFF_MAXNUMBITS)
                return false;
            if (!HUFF_getbits(br, 1, &v))
                return false;
        }
        while (!v);
    }

    if (n > 16)
    {
        if (!HUFF_getbits(br, n-16, &v))
            return false;
        if (!HUFF_getbits(br, 16, &v1))
            return false;
        *num = (v1|(v<<16)) + (1u<<n) - 4;
    }
    else
    {
        if (!HUFF_getbits(br, n, &v))
            return false;
        *num = v + (1u<<n) - 4;
    }
    return true;
}

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

/****************************************************************/
/*  Information Functions                                       */
/****************************************************************/

/* check for reasonable header: */
/* 30fb..35fb header */

bool GCALL HUFF_is(const void *compresseddata)
{
    bool ok=false;
    int packtype=ggetm(compresseddata,2);

    if (packtype==0x30fb ||
     packtype==0x31fb ||
     packtype==0x32fb ||
     packtype==0x33fb ||
     packtype==0x34fb ||
     packtype==0x35fb ||
     packtype==0xb0fb ||
     packtype==0xb1fb ||
     packtype==0xb2fb ||
     packtype==0xb3fb ||
     packtype==0xb4fb ||
     packtype==0xb5fb)
        ok = true;

    return(ok);
}


/****************************************************************/
/*  Decode Functions                                            */
/****************************************************************/

int GCALL HUFF_size(const void *compresseddata)
{
    int len=0;
    int packtype=ggetm(compresseddata,2);
    int ssize=(packtype&0x8000)?4:3;

    if (packtype&0x100)     /* 31fb 33fb 35fb */
    {
        len = ggetm((char *)compresseddata+2+ssize,ssize);
    }
    else                    /* 30fb 32fb 34fb */
    {
        len = ggetm((char *)compresseddata+2,ssize);
    }

    return(len);
}

// TheSuperHackers @bugfix lucasduffey 20/12/2026 Decode Huff data without reading or writing past the given buffers.
// Returns the uncompressed size, or 0 if the data is invalid, does not fit in dest or does not decode to the size in its header.
int GCALL HUFF_decode_bounded(void *dest, int destsize, const void *compresseddata, int compressedsize)
{
    struct HuffBitReader br;
    unsigned int   type;
    unsigned int   ulen;
    unsigned int   v;
    unsigned int   clue;
    unsigned int   bitnum;
    unsigned int   basecmp;
    unsigned int   cmp;
    unsigned int   index;
    unsigned int   num;
    unsigned int   numchars;
    int            numbits;
    int            i;
    unsigned int   deltatbl[HUFF_MAXCODEBITS+1];
    unsigned int   cmptbl[HUFF_MAXCODEBITS+1];
    unsigned char  codetbl[256];
    unsigned char  leap[256];
    unsigned char  nextchar;
    unsigned char  code;
    unsigned char  *d;
    unsigned char  *dstart;
    unsigned char  *dend;

    if (!dest || !compresseddata || destsize < 0 || compressedsize < 2)
        return 0;
    if (!HUFF_is(compresseddata))
        return 0;

    br.s = (const unsigned char *) compresseddata;
    br.send = br.s + compressedsize;
    br.bits = 0;
    br.nbits = 0;
    br.pad = 0;

    /* header */

    if (!HUFF_getbits(&br, 16, &type))
        return 0;

    if (type&0x8000)                    /* 4 byte size field */
    {
        if (type&0x100)                 /* skip ulen */
        {
            if (!HUFF_getbits(&br, 16, &v) || !HUFF_getbits(&br, 16, &v))
                return 0;
        }
        if (!HUFF_getbits(&br, 16, &v) || !HUFF_getbits(&br, 16, &ulen))
            return 0;
    }
    else
    {
        if (type&0x100)                 /* skip ulen */
        {
            if (!HUFF_getbits(&br, 8, &v) || !HUFF_getbits(&br, 16, &v))
                return 0;
        }
        if (!HUFF_getbits(&br, 8, &v) || !HUFF_getbits(&br, 16, &ulen))
            return 0;
    }
    ulen |= (v<<16);
    type &= ~0x100;

    if (ulen > (unsigned int)destsize)
        return 0;

    if (!HUFF_getbits(&br, 8, &clue))   /* clue byte */
        return 0;

    /* decode bitnums: the number of codes of each length */

    numchars = 0;
    numbits = 1;
    basecmp = 0;
    do
    {
        if (numbits > HUFF_MAXCODEBITS)
            return 0;
        basecmp <<= 1;
        deltatbl[numbits] = basecmp-numchars;

        if (!HUFF_getnum(&br, &bitnum))
            return 0;
        if (bitnum > 256-numchars)      /* more codes than byte values */
            return 0;
        numchars += bitnum;
        basecmp += bitnum;
        if (basecmp > (1u<<numbits))    /* more codes than fit in numbits bits */
            return 0;

        cmp = 0;
        if (bitnum)                     /* left justify cmp */
            cmp = (basecmp << (16-numbits)) & 0xffff;
        cmptbl[numbits++] = cmp;
    }
    while (!bitnum || cmp);             /* n+1 bits in cmp? */
    cmptbl[numbits-1] = 0xffffffff;     /* force match on most bits */

    /* decode leapfrog code table */

    memset(leap, 0, sizeof(leap));
    nextchar = (unsigned char) -1;
    for (i=0; i<(int)numchars; ++i)
    {
        if (!HUFF_getnum(&br, &num))
            return 0;
        if (num >= (unsigned int)(256-i))   /* skips more than the free byte values */
            return 0;
        ++num;
        do
        {
            ++nextchar;
            if (!leap[nextchar])
                --num;
        } while (num);
        leap[nextchar] = 1;
        codetbl[i] = nextchar;
    }

    /* main decoder */

    dstart = (unsigned char *) dest;
    d = dstart;
    dend = dstart + ulen;

    for (;;)
    {
        HUFF_fill(&br);
        cmp = br.bits >> 16;            /* 16 bit left justified compare */
        numbits = 1;
        while (cmp >= cmptbl[numbits])  /* stops at the longest code length */
            ++numbits;

        index = (br.bits >> (32-numbits)) - deltatbl[numbits];
        if (index >= numchars)
            return 0;
        if (!HUFF_skipbits(&br, numbits))
            return 0;
        code = codetbl[index];

        if (code != clue)
        {
            if (d >= dend)
                return 0;
            *d++ = code;
            continue;
        }

        /* handle clue */

        if (!HUFF_getnum(&br, &num))
            return 0;
        if (num)                        /* runlength sequence */
        {
            if (d == dstart || num > (unsigned int)(dend-d))
                return 0;
            memset(d, d[-1], num);
            d += num;
            continue;
        }

        if (!HUFF_getbits(&br, 1, &v))  /* End Of File */
            return 0;
        if (v)
            break;

        if (!HUFF_getbits(&br, 8, &v))  /* explicit byte */
            return 0;
        if (d >= dend)
            return 0;
        *d++ = (unsigned char) v;
    }

    if (d != dend)
        return 0;

    /* undelta */

    {
        unsigned int sum;
        unsigned int nextsum;

        if (type==0x32fb || type==0xb2fb)                   /* deltaed? */
        {
            sum = 0;
            for (d=dstart; d<dend; ++d)
            {
                sum += *d;
                *d = (unsigned char) sum;
            }
        }
        else if (type==0x34fb || type==0xb4fb)              /* accelerated? */
        {
            sum = 0;
            nextsum = 0;
            for (d=dstart; d<dend; ++d)
            {
                sum += *d;
                nextsum += sum;
                *d = (unsigned char) nextsum;
            }
        }
    }

    return (int)ulen;
}

#endif

