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
//  Enabled with -trace <file.csv>. Read-only observer: never changes game
//  state, so demo sync is unaffected.
//
//  One CSV, one row per line:
//    tic,type,x,y,z,angle,speed,sector,health,armor,weapon,kills,items,secrets,
//    fwd,side,turn,buttons,ammo_clip,ammo_shell,ammo_misl,ammo_cell,detail
//  (ammo_* = player->ammo[am_clip], [am_shell], [am_misl], [am_cell]; the enum order is clip, shell, cell, misl)
//  type = "tic" for the once-per-gametic player snapshot, otherwise an event:
//    kill, pickup, line_cross, line_use, line_shoot, damage, hit, fire, death, secret, key, exit
//  kill: thing=<sprite>;type=<mobjtype>;tx;ty;id=<THINGS lump index> (mobj->index, the map
//    thing it was spawned from) or id=- for a monster spawned during play (lost souls etc.)
//  damage: damage taken by the player (or a voodoo doll): amount;source;inflictor
//  hit: damage taken by any other thing (monsters, barrels): target=<sprite>;id=<index or ->;
//    amount;source;inflictor;target_health=<health before this damage>
//  fire: the player starts a weapon attack (P_FireWeapon: once per trigger pull and once per
//    refire while the button is held, not per bullet/pellet); weapon=<readyweapon>;refire=<n>.
//    The ammo columns are the count before the attack's ammo is taken.
//  death: the player died (P_KillMobj on the player's mobj or a voodoo doll), written
//    right after the killing damage row; detail killer=<source>;inflictor=<inflictor>;
//    damage=<amount> from that damage (none/0 if the death had no damage that tic)
//  (kill rows are counted monsters dying, not the player)
//  For events, x/y/z/angle/... are the player's state at that moment;
//  detail holds event specifics as key=value pairs separated by ';'.
//

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "doomstat.h"
#include "info.h"
#include "p_spec.h"
#include "m_file.h"
#include "lprintf.h"
#include "i_system.h"

#include "dsda/args.h"

#include "trace.h"

extern int num_sprites;

static FILE* trace_file;

static void dsda_CloseTrace(void) {
  if (trace_file) {
    fclose(trace_file);
    trace_file = NULL;
  }
}

void dsda_InitTrace(void) {
  dsda_arg_t* arg = dsda_Arg(dsda_arg_trace);

  if (!arg->found)
    return;

  trace_file = M_OpenFile(arg->value.v_string, "w");
  if (!trace_file) {
    lprintf(LO_ERROR, "dsda_InitTrace: unable to open %s\n", arg->value.v_string);
    return;
  }

  fprintf(trace_file,
          "tic,type,x,y,z,angle,speed,sector,health,armor,weapon,kills,items,secrets,"
          "fwd,side,turn,buttons,ammo_clip,ammo_shell,ammo_misl,ammo_cell,detail\n");

  I_AtExit(dsda_CloseTrace, true, "dsda_CloseTrace", exit_priority_normal);
}

static player_t* dsda_TracePlayer(void) {
  player_t* player = &players[displayplayer];

  return player->mo ? player : NULL;
}

static const char* dsda_ThingName(mobj_t* mo) {
  if (!mo)
    return "none";

  if (mo->player)
    return "player";

  if (mo->sprite >= 0 && mo->sprite < num_sprites && sprnames[mo->sprite])
    return sprnames[mo->sprite];

  return "unknown";
}

// the map thing (THINGS lump index) a mobj was spawned from, "-" if spawned during play
static const char* dsda_ThingId(mobj_t* mo, char* buf, size_t size) {
  if (mo->index < 0 || !mo->spawnpoint.type)
    return "-";

  snprintf(buf, size, "%d", mo->index);
  return buf;
}

static void dsda_TraceRow(const char* type, const char* detail) {
  player_t* player;
  mobj_t* mo;
  double speed;

  if (!trace_file || gamestate != GS_LEVEL)
    return;

  player = dsda_TracePlayer();
  if (!player)
    return;

  mo = player->mo;
  speed = sqrt((double) mo->momx * mo->momx + (double) mo->momy * mo->momy) / FRACUNIT;

  fprintf(trace_file,
          "%d,%s,%.2f,%.2f,%.2f,%.2f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s\n",
          leveltime, type,
          (double) mo->x / FRACUNIT, (double) mo->y / FRACUNIT, (double) mo->z / FRACUNIT,
          (double) mo->angle * 360.0 / 4294967296.0,
          speed,
          mo->subsector ? mo->subsector->sector->iSectorID : -1,
          player->health, player->armorpoints[ARMOR_ARMOR], player->readyweapon,
          player->killcount, player->itemcount, player->secretcount,
          player->cmd.forwardmove, player->cmd.sidemove, player->cmd.angleturn,
          player->cmd.buttons,
          player->ammo[am_clip], player->ammo[am_shell], player->ammo[am_misl], player->ammo[am_cell],
          detail ? detail : "");
}

void dsda_TraceTic(void) {
  dsda_TraceRow("tic", NULL);
}

// the last damage taken by a player (or a voodoo doll), for the death row
static struct {
  int tic;
  int amount;
  char killer[16];
  char inflictor[16];
} last_damage = { -1, 0, "none", "none" };

void dsda_TraceDeath(mobj_t* thing) {
  char detail[128], id[16];

  if (!trace_file)
    return;

  // P_KillMobj on a player mobj or a voodoo doll: the player dies (PST_DEAD)
  if (thing->player) {
    int same_tic = last_damage.tic == leveltime;

    snprintf(detail, sizeof(detail), "killer=%s;inflictor=%s;damage=%d",
             same_tic ? last_damage.killer : "none",
             same_tic ? last_damage.inflictor : "none",
             same_tic ? last_damage.amount : 0);
    dsda_TraceRow("death", detail);
    return;
  }

  if (!(thing->flags & MF_COUNTKILL))
    return;

  snprintf(detail, sizeof(detail), "thing=%s;type=%d;tx=%.0f;ty=%.0f;id=%s",
           dsda_ThingName(thing), thing->type,
           (double) thing->x / FRACUNIT, (double) thing->y / FRACUNIT,
           dsda_ThingId(thing, id, sizeof(id)));
  dsda_TraceRow("kill", detail);
}

void dsda_TracePickup(mobj_t* special) {
  char detail[128];

  if (!trace_file)
    return;

  snprintf(detail, sizeof(detail), "thing=%s;type=%d;counted=%d;tx=%.0f;ty=%.0f",
           dsda_ThingName(special), special->type, !!(special->flags & MF_COUNTITEM),
           (double) special->x / FRACUNIT, (double) special->y / FRACUNIT);
  dsda_TraceRow("pickup", detail);
}

void dsda_TraceLine(line_t* line, mobj_t* mo, const char* how) {
  static int last_line = -1, last_tic = -1;
  char type[32], detail[128];

  if (!trace_file || !mo || !mo->player || !line->special)
    return;

  if (
    !strcmp(how, "shoot") &&
    line->special != 24 && line->special != 46 && line->special != 47 &&
    line->special < GenCrusherBase
  )
    return;

  // repeatable walkover lines fire on every crossing; collapse same-tic repeats
  if (line->iLineID == last_line && leveltime == last_tic)
    return;
  last_line = line->iLineID;
  last_tic = leveltime;

  snprintf(type, sizeof(type), "line_%s", how);
  snprintf(detail, sizeof(detail), "line=%d;special=%d;tag=%d",
           line->iLineID, line->special, line->id);
  dsda_TraceRow(type, detail);
}

void dsda_TraceDamage(mobj_t* target, mobj_t* inflictor, mobj_t* source, int damage) {
  char detail[128];

  if (!trace_file)
    return;

  // damage dealt to anything but the player (monsters, barrels); called before the damage is
  // subtracted, so target->health is the health before this hit
  if (!target->player) {
    char id[16];

    snprintf(detail, sizeof(detail), "target=%s;id=%s;amount=%d;source=%s;inflictor=%s;target_health=%d",
             dsda_ThingName(target), dsda_ThingId(target, id, sizeof(id)), damage,
             dsda_ThingName(source), dsda_ThingName(inflictor), target->health);
    dsda_TraceRow("hit", detail);
    return;
  }

  snprintf(detail, sizeof(detail), "amount=%d;source=%s;inflictor=%s",
           damage, dsda_ThingName(source), dsda_ThingName(inflictor));
  dsda_TraceRow("damage", detail);

  // remembered for the death row: P_KillMobj does not get the inflictor or the damage
  last_damage.tic = leveltime;
  last_damage.amount = damage;
  snprintf(last_damage.killer, sizeof(last_damage.killer), "%s", dsda_ThingName(source));
  snprintf(last_damage.inflictor, sizeof(last_damage.inflictor), "%s", dsda_ThingName(inflictor));
}

// called from P_FireWeapon: one row per attack started (trigger pull or refire), not per bullet
void dsda_TraceFire(player_t* player) {
  char detail[32];

  if (!trace_file || player != dsda_TracePlayer())
    return;

  snprintf(detail, sizeof(detail), "weapon=%d;refire=%d", player->readyweapon, player->refire);
  dsda_TraceRow("fire", detail);
}

void dsda_TraceSecret(void) {
  dsda_TraceRow("secret", NULL);
}

void dsda_TraceCard(int card) {
  char detail[32];

  snprintf(detail, sizeof(detail), "card=%d", card);
  dsda_TraceRow("key", detail);
}

void dsda_TraceExit(int secret) {
  dsda_TraceRow("exit", secret ? "secret=1" : "secret=0");

  if (trace_file)
    fflush(trace_file);
}
