//
// Copyright(C) 2026
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	DSDA Trace - per-tic CSV export of player state and game events
//

#ifndef __DSDA_TRACE__
#define __DSDA_TRACE__

#include "r_defs.h"
#include "d_items.h"
#include "p_mobj.h"
#include "d_player.h"

void dsda_InitTrace(void);
void dsda_TraceTic(void);
void dsda_TraceDeath(mobj_t* thing);
void dsda_TracePickup(mobj_t* special);
void dsda_TraceLine(line_t* line, mobj_t* mo, const char* how);
void dsda_TraceDamage(mobj_t* target, mobj_t* inflictor, mobj_t* source, int damage);
void dsda_TraceFire(player_t* player);
void dsda_TraceSecret(void);
void dsda_TraceCard(int card);
void dsda_TraceExit(int secret);
void dsda_TraceExplodeStart(mobj_t* spot, mobj_t* source, int damage, int distance);
void dsda_TraceExplodeEnd(void);
void dsda_TraceSprayStart(mobj_t* ball);
void dsda_TraceSprayEnd(void);

#endif
