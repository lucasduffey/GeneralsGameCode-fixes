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

#ifndef __BTRREAD
#define __BTRREAD 1

#include <string.h>
#include "codex.h"
#include "btreecodex.h"

/****************************************************************/
/*  Internal Functions                                          */
/****************************************************************/

// TheSuperHackers @bugfix lucasduffey 20/12/2026 Decode BTree data without reading or writing past the given buffers.
// The tree and the token stream come from the file, so every read, every write and the tree depth are checked.

struct BTreeDecodeContext
{
    signed char    cluetbl[256];
    unsigned char  left[256];
    unsigned char  right[256];
    unsigned char  *d;
    unsigned char  *dend;
};

/* A node expands to a pair of nodes. An honest tree has no cycle, so a path
   down it visits each of the at most 256 nodes once. A deeper path is a cycle. */
#define BTREE_MAXDEPTH 256

static bool BTREE_chase(struct BTreeDecodeContext *DC, unsigned char node, int depth)
{
    signed char c = DC->cluetbl[node];
    if (c)
    {
        /* the clue byte is never a child in an honest tree */
        if (c > 0 || depth >= BTREE_MAXDEPTH)
            return false;
        if (!BTREE_chase(DC,DC->left[node],depth+1))
            return false;
        return BTREE_chase(DC,DC->right[node],depth+1);
    }
    if (DC->d >= DC->dend)
        return false;
    *DC->d++ = node;
    return true;
}

/****************************************************************/
/*  Information Functions                                       */
/****************************************************************/

/* check for reasonable header: */
/* 46fb header */

bool GCALL BTREE_is(const void *compresseddata)
{
    bool ok=false;

    if (ggetm(compresseddata,2)==0x46fb ||
     ggetm(compresseddata,2)==0x47fb)
        ok = true;

    return(ok);
}


/****************************************************************/
/*  Decode Functions                                            */
/****************************************************************/

int GCALL BTREE_size(const void *compresseddata)
{
    int len=0;

    if (ggetm(compresseddata,2)==0x46fb)
    {
        len = ggetm((char *)compresseddata+2,3);
    }
    else
    {
        len = ggetm((char *)compresseddata+2+3,3);
    }

    return(len);
}

// TheSuperHackers @bugfix lucasduffey 20/12/2026 Decode BTree data without reading or writing past the given buffers.
// Returns the uncompressed size, or 0 if the data is invalid, does not fit in dest or does not decode to the size in its header.
int GCALL BTREE_decode_bounded(void *dest, int destsize, const void *compresseddata, int compressedsize)
{
    const unsigned char *s;
    const unsigned char *send;
    unsigned int  type;
    unsigned int  ulen;
    int           node;
    int           i;
    int           nodes;
    int           clue;
    signed char   c;
    struct BTreeDecodeContext DC;

    if (!dest || !compresseddata || destsize < 0 || compressedsize < 2)
        return 0;

    s = (const unsigned char *) compresseddata;
    send = s + compressedsize;

    type = ggetm(s,2);
    s += 2;
    if (type!=0x46fb && type!=0x47fb)
        return 0;

    if (type==0x47fb)                           /* skip ulen */
    {
        if (send-s < 3)
            return 0;
        s += 3;
    }

    if (send-s < 3+2)                           /* ulen, clue, nodes */
        return 0;
    ulen = ggetm(s,3);
    s += 3;
    if (ulen > (unsigned int)destsize)
        return 0;

    DC.d = (unsigned char *) dest;
    DC.dend = DC.d + ulen;

    for (i=0;i<256;++i)                         /* 0 means a code is a leaf */
    {
        DC.cluetbl[i] = 0;
        DC.left[i] = 0;
        DC.right[i] = 0;
    }

    clue = *s++;
    DC.cluetbl[clue] = 1;                       /* mark clue as special */

    nodes = *s++;
    if (send-s < nodes*3)
        return 0;
    for (i=0;i<nodes;++i)
    {   node = *s++;
        DC.left[node]  = *s++;
        DC.right[node] = *s++;
        DC.cluetbl[node] = (signed char)-1;
    }

    for (;;)
    {
        if (s >= send)
            return 0;
        node = (int) *s++;
        c=DC.cluetbl[node];
        if (!c)
        {
            if (DC.d >= DC.dend)
                return 0;
            *DC.d++ = (unsigned char) node;
            continue;
        }
        if (c<0)
        {
            if (!BTREE_chase(&DC,DC.left[node],1))
                return 0;
            if (!BTREE_chase(&DC,DC.right[node],1))
                return 0;
            continue;
        }
        if (s >= send)
            return 0;
        node = (int) *s++;
        if (node)
        {
            if (DC.d >= DC.dend)
                return 0;
            *DC.d++ = (unsigned char) node;
            continue;
        }
        break;
    }

    if (DC.d != DC.dend)
        return 0;
    return (int)ulen;
}

#endif

