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

#ifndef __REFREAD
#define __REFREAD 1

#include <string.h>
#include "codex.h"
#include "refcodex.h"

/****************************************************************/
/*  Information Functions                                       */
/****************************************************************/

/* check for reasonable header: */
/* 10fb header */

bool GCALL REF_is(const void *compresseddata)
{
    bool ok=false;
    int packtype=ggetm(compresseddata,2);

    if (packtype==0x10fb ||
     packtype==0x11fb ||
     packtype==0x90fb ||
     packtype==0x91fb)
        ok = true;

    return(ok);
}


/****************************************************************/
/*  Decode Functions                                            */
/****************************************************************/

int GCALL REF_size(const void *compresseddata)
{
    int len=0;
    int packtype=ggetm(compresseddata,2);
    int ssize=(packtype&0x8000)?4:3;

    if (packtype&0x100)     /* 11fb */
    {
        len = ggetm((char *)compresseddata+2+ssize,ssize);
    }
    else                    /* 10fb */
    {
        len = ggetm((char *)compresseddata+2,ssize);
    }

    return(len);
}


// TheSuperHackers @bugfix lucasduffey 06/12/2026 Decode RefPack data without reading or writing past the given buffers.
// Returns the uncompressed size, or 0 if the data is invalid or does not fit in dest.
// TheSuperHackers @bugfix lucasduffey 20/12/2026 This replaces REF_decode, which trusted the data and wrote past dest.
int GCALL REF_decode_bounded(void *dest, int destsize, const void *compresseddata, int compressedsize)
{
    const unsigned char *s;
    const unsigned char *send;
    const unsigned char *ref;
    unsigned char *d;
    unsigned char *dstart;
    unsigned char *dend;
    unsigned int  first;
    unsigned int  second;
    unsigned int  third;
    unsigned int  forth;
    unsigned int  run;
    unsigned int  refrun;
    unsigned int  dist;
    unsigned int  type;
    unsigned int  ulen;
    int           sizebytes;
    int           i;
    bool          eof;

    if (!dest || !compresseddata || destsize < 0 || compressedsize < 2)
        return 0;

    s = (const unsigned char *) compresseddata;
    send = s + compressedsize;
    d = (unsigned char *) dest;
    dstart = d;

    type = *s++;
    type = (type<<8) + *s++;
    if ((type & 0x7EFF) != 0x10FB)                /* 10fb, 11fb, 90fb or 91fb only, as REF_is */
        return 0;

    sizebytes = (type&0x8000) ? 4 : 3;
    if (type&0x100)                               /* skip ulen */
    {
        if (send-s < sizebytes)
            return 0;
        s += sizebytes;
    }
    if (send-s < sizebytes)
        return 0;
    ulen = 0;
    for (i=0; i<sizebytes; ++i)
        ulen = (ulen<<8) + *s++;

    if (ulen > (unsigned int)destsize)
        return 0;
    dend = dstart + ulen;

    for (;;)
    {
        if (s >= send)
            return 0;
        first = *s++;
        if (!(first&0x80))          /* short form */
        {
            if (send-s < 1)
                return 0;
            second = *s++;
            run = first&3;
            dist = ((first&0x60)<<3) + second;
            refrun = ((first&0x1c)>>2)+3;
        }
        else if (!(first&0x40))     /* int form */
        {
            if (send-s < 2)
                return 0;
            second = *s++;
            third = *s++;
            run = second>>6;
            dist = ((second&0x3f)<<8) + third;
            refrun = (first&0x3f)+4;
        }
        else if (!(first&0x20))     /* very int form */
        {
            if (send-s < 3)
                return 0;
            second = *s++;
            third = *s++;
            forth = *s++;
            run = first&3;
            dist = ((first&0x10)>>4<<16) + (second<<8) + third;
            refrun = ((first&0x0c)>>2<<8) + forth + 5;
        }
        else
        {
            run = ((first&0x1f)<<2)+4;  /* literal */
            eof = (run>112);
            if (eof)
                run = first&3;          /* eof (+0..3 literal) */
            if ((unsigned int)(send-s) < run || (unsigned int)(dend-d) < run)
                return 0;
            memcpy(d, s, run);
            d += run;
            s += run;
            if (eof)
                break;
            continue;
        }

        if ((unsigned int)(send-s) < run || (unsigned int)(dend-d) < run)
            return 0;
        memcpy(d, s, run);
        d += run;
        s += run;

        if (dist >= (unsigned int)(d-dstart) || (unsigned int)(dend-d) < refrun)
            return 0;
        ref = d-1-dist;
        while (refrun--)
            *d++ = *ref++;      /* may overlap, so copy one byte at a time */
    }

    if (d != dend)
        return 0;
    return (int)ulen;
}

#endif

