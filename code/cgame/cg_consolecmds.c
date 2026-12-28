/*
===========================================================================

Return to Castle Wolfenstein single player GPL Source Code
Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. 

This file is part of the Return to Castle Wolfenstein single player GPL Source Code (RTCW SP Source Code).  

RTCW SP Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

RTCW SP Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with RTCW SP Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the RTCW SP Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the RTCW SP Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

/*
 * name:		cg_consolecmds.c
 *
 * desc:		text commands typed in at the local console, or executed by a key binding
 *
*/


#include "cg_local.h"
#include "../ui/ui_shared.h"



void CG_TargetCommand_f( void ) {
	int targetNum;
	char test[4];

	targetNum = CG_CrosshairPlayer();
	if ( targetNum == -1 ) {
		return;
	}

	trap_Argv( 1, test, 4 );
	trap_SendClientCommand( va( "gc %i %i", targetNum, atoi( test ) ) );
}



/*
=================
CG_SizeUp_f

Keybinding command
=================
*/
static void CG_SizeUp_f( void ) {
	trap_Cvar_Set( "cg_viewsize", va( "%i",(int)( cg_viewsize.integer + 10 ) ) );
}


/*
=================
CG_SizeDown_f

Keybinding command
=================
*/
static void CG_SizeDown_f( void ) {
	trap_Cvar_Set( "cg_viewsize", va( "%i",(int)( cg_viewsize.integer - 10 ) ) );
}


/*
=============
CG_Viewpos_f

Debugging command to print the current position
=============
*/
static void CG_Viewpos_f( void ) {
	CG_Printf( "(%i %i %i) : %i\n", (int)cg.refdef.vieworg[0],
			   (int)cg.refdef.vieworg[1], (int)cg.refdef.vieworg[2],
			   (int)cg.refdefViewAngles[YAW] );
}


static void CG_ScoresDown_f( void ) {
	if ( cg.scoresRequestTime + 2000 < cg.time ) {
		// the scores are more than two seconds out of data,
		// so request new ones
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );

		// leave the current scores up if they were already
		// displayed, but if this is the first hit, clear them out
		if ( !cg.showScores ) {
			cg.showScores = qtrue;
			cg.numScores = 0;
		}
	} else {
		// show the cached contents even if they just pressed if it
		// is within two seconds
		cg.showScores = qtrue;
	}
}

static void CG_ScoresUp_f( void ) {
	if ( cg.showScores ) {
		cg.showScores = qfalse;
		cg.scoreFadeTime = cg.time;
	}
}


extern menuDef_t *menuScoreboard;
void Menu_Reset( void );          // FIXME: add to right include file

static void CG_LoadHud_f( void ) {
	CG_LoadHudMenu();
	menuScoreboard = NULL;
}

// TTimo: defined but not used
/*
static void CG_scrollScoresDown_f( void) {
	if (menuScoreboard && cg.scoreBoardShowing) {
		Menu_ScrollFeeder(menuScoreboard, FEEDER_SCOREBOARD, qtrue);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_REDTEAM_LIST, qtrue);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_BLUETEAM_LIST, qtrue);
	}
}


static void CG_scrollScoresUp_f( void) {
	if (menuScoreboard && cg.scoreBoardShowing) {
		Menu_ScrollFeeder(menuScoreboard, FEEDER_SCOREBOARD, qfalse);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_REDTEAM_LIST, qfalse);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_BLUETEAM_LIST, qfalse);
	}
}


static void CG_spWin_f( void) {
	trap_Cvar_Set("cg_cameraOrbit", "2");
	trap_Cvar_Set("cg_cameraOrbitDelay", "35");
	trap_Cvar_Set("cg_thirdPerson", "1");
	trap_Cvar_Set("cg_thirdPersonAngle", "0");
	trap_Cvar_Set("cg_thirdPersonRange", "100");
//	CG_AddBufferedSound(cgs.media.winnerSound);
	//trap_S_StartLocalSound(cgs.media.winnerSound, CHAN_ANNOUNCER);
	CG_CenterPrint("YOU WIN!", SCREEN_HEIGHT * .30, 0);
}

static void CG_spLose_f( void) {
	trap_Cvar_Set("cg_cameraOrbit", "2");
	trap_Cvar_Set("cg_cameraOrbitDelay", "35");
	trap_Cvar_Set("cg_thirdPerson", "1");
	trap_Cvar_Set("cg_thirdPersonAngle", "0");
	trap_Cvar_Set("cg_thirdPersonRange", "100");
//	CG_AddBufferedSound(cgs.media.loserSound);
	//trap_S_StartLocalSound(cgs.media.loserSound, CHAN_ANNOUNCER);
	CG_CenterPrint("YOU LOSE...", SCREEN_HEIGHT * .30, 0);
}
*/

//----(SA)	item (key/pickup) drawing
static void CG_InventoryDown_f( void ) {
	cg.showItems = qtrue;
}

static void CG_InventoryUp_f( void ) {
	cg.showItems = qfalse;
	cg.itemFadeTime = cg.time;
}

//----(SA)	end

static void CG_WeaponWheelDown_f( void ) {

	if (cg.snap->ps.eFlags & EF_MG42_ACTIVE)
	{
		return;
	}

	if (cg.snap->ps.eFlags & EF_DEAD)
	{
		return;
	}

	if ( cg.zoomedScope ) {
		return;
	}

	if ( cg.zoomedBinoc ) {
		return;
	}

	// don't let a buffered/mashed keypress open the wheel during a cutscene or at intermission
	if ( cg.snap->ps.pm_type == PM_FREEZE || cg.snap->ps.pm_type == PM_INTERMISSION ) {
		return;
	}

	// don't open the wheel (and its slowmo/vignette side effects) if there's nothing to select
	{
		int visibleWeapons[MAX_WEAPONS];
		if ( CG_CollectWeaponWheelWeapons( visibleWeapons, MAX_WEAPONS ) <= 0 ) {
			return;
		}
	}

	cg.weaponWheel.openTime = cg.time;

	cgs.cursorX = SCREEN_WIDTH * 0.35f;
	cgs.cursorY = SCREEN_HEIGHT * 0.5f;

	cg.weaponWheel.stickX = 0.0f;
	cg.weaponWheel.stickY = 0.0f;

	cg.weaponWheel.active = qtrue;
	trap_Cvar_Set( "cg_weaponWheelActive", "1" );

	cg.weaponWheel.hoveredBank = 0;
	cg.weaponWheel.hoveredWeapon = 0;
	cg.weaponWheel.latchedWeapon = 0;
	cg.weaponWheel.lastWeapon = 0;

	trap_SendClientCommand( "wwheel 1" );
}

static void CG_WeaponWheelUp_f( void ) {
	if ( !cg.weaponWheel.active ) {
		return;
	}

	cg.weaponWheel.stickX = 0.0f;
	cg.weaponWheel.stickY = 0.0f;

	cg.weaponWheel.active = qfalse;
	trap_Cvar_Set( "cg_weaponWheelActive", "0" );

	trap_SendClientCommand( "wwheel 0" );

	int weapon = cg.weaponWheel.latchedWeapon > 0
					 ? cg.weaponWheel.latchedWeapon
					 : cg.weaponWheel.hoveredWeapon;

	if (weapon > 0)
	{
		CG_FinishWeaponChange(cg.weaponSelect, weapon);
	}
}

static void CG_TellTarget_f( void ) {
	int clientNum;
	char command[128];
	char message[128];

	clientNum = CG_CrosshairPlayer();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "tell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}

static void CG_TellAttacker_f( void ) {
	int clientNum;
	char command[128];
	char message[128];

	clientNum = CG_LastAttacker();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "tell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}


// TTimo: defined but not used
/*
static void CG_NextTeamMember_f( void ) {
  CG_SelectNextPlayer();
}

static void CG_PrevTeamMember_f( void ) {
  CG_SelectPrevPlayer();
}
*/

/////////// cameras

#define MAX_CAMERAS 64  // matches define in splines.cpp
qboolean cameraInuse[MAX_CAMERAS];

int CG_LoadCamera( const char *name ) {
	int i;
	for ( i = 1; i < MAX_CAMERAS; i++ ) {    // start at '1' since '0' is always taken by the cutscene camera
		if ( !cameraInuse[i] ) {
			if ( trap_loadCamera( i, name ) ) {
				cameraInuse[i] = qtrue;
				return i;
			}
		}
	}
	return -1;
}

void CG_FreeCamera( int camNum ) {
	cameraInuse[camNum] = qfalse;
}


static void CG_LoadWeapons_f( void ) {
	int i;

	for ( i = WP_KNIFE; i < WP_NUM_WEAPONS; i++ ) {
			CG_RegisterWeapon( i, qtrue );
	}
}

/*
==============
CG_StartCamera
==============
*/
void CG_StartCamera( const char *name, qboolean startBlack ) {
	char lname[MAX_QPATH];

	//if ( cg.predictedPlayerState.stats[STAT_HEALTH] <= 0 )	// don't allow camera to start if you're dead
	//	return;

	COM_StripExtension( name, lname, sizeof( lname ) );    //----(SA)	added
	Q_strcat( lname, sizeof( lname ), ".camera" );

	if ( trap_loadCamera( CAM_PRIMARY, va( "cameras/%s", lname ) ) ) {
		cg.cameraMode = qtrue;				// camera on in cgame
		if ( startBlack ) {
			CG_Fade( 0, 0, 0, 255, cg.time, 0 );		// go black
		}
		trap_Cvar_Set( "cg_letterbox", "1" ); // go letterbox
		trap_SendClientCommand( "startCamera" );	// camera on in game
		trap_startCamera( CAM_PRIMARY, cg.time );	// camera on in client
	} else {
		//----(SA)	removed check for cams in main dir
		cg.cameraMode = qfalse;                 // camera off in cgame
		trap_SendClientCommand( "stopCamera" );    // camera off in game
		trap_stopCamera( CAM_PRIMARY );           // camera off in client
		CG_Fade( 0, 0, 0, 0, cg.time, 0 );        // ensure fadeup
		trap_Cvar_Set( "cg_letterbox", "0" );
		CG_Printf( "Unable to load camera %s\n",lname );
	}
}

/*
===================
CG_DumpCastAi_f

Dump a ai_zombie definition to the ents file
===================
*/
static void CG_DumpCastAi_f( void ) {
	char aicastfilename[MAX_QPATH];
	char ainame[MAX_STRING_CHARS];
	char aitype[MAX_STRING_CHARS];
	char *aiautoname;
	char *extptr, *buffptr;
	char buff[1024];
	fileHandle_t f;
	int autonumber = 0;


	trap_Cvar_VariableStringBuffer( "cg_entityEditCounter", buff, sizeof( buff ) );
	autonumber = atoi( buff );

	// Check for argument
	if ( trap_Argc() < 2 ) {
		CG_Printf( "Usage: dumpcastai <type> [name]\n" );
		return;
	}
	trap_Argv( 1, aitype, sizeof( aitype ) );

	if ( strcmp( "ai_soldier", aitype ) &&
		 strcmp( "ai_american", aitype ) &&
		 strcmp( "ai_zombie", aitype ) &&
		 strcmp( "ai_warzombie", aitype ) &&
		 strcmp( "ai_venom", aitype ) &&
		 strcmp( "ai_loper", aitype ) &&
		 strcmp( "ai_boss_helga", aitype ) &&
		 strcmp( "ai_boss_heinrich", aitype ) &&
		 strcmp( "ai_eliteguard", aitype ) &&
		 strcmp( "ai_stimsoldier_dual", aitype ) &&
		 strcmp( "ai_stimsoldier_rocket", aitype ) &&
		 strcmp( "ai_stimsoldier_tesla", aitype ) &&
		 strcmp( "ai_supersoldier", aitype ) &&
		 strcmp( "ai_protosoldier", aitype ) &&
		 strcmp( "ai_frogman", aitype ) &&
		 strcmp( "ai_blackguard", aitype ) &&
		 strcmp( "ai_partisan", aitype ) &&
		 strcmp( "ai_civilian", aitype ) &&
		 strcmp( "ai_priest", aitype ) &&
		 strcmp( "ai_xshepherd", aitype ) &&
		 strcmp( "ai_dog", aitype ) &&
		 strcmp( "ai_russian", aitype ) &&
		 strcmp( "ai_mercenary", aitype ) &&
		 strcmp( "ai_trench", aitype ) ) {

		CG_Printf( "Wrong type\n" );
		CG_Printf( "Usage: dumpcastai <type> [name]\n" );
		return;
	}

	if ( trap_Argc() == 3 ) {
		trap_Argv( 2, ainame, sizeof( ainame ) );
	} else
	{
		aiautoname = va( "reinforce_%s_%d", aitype, autonumber++ );
		Q_strncpyz( ainame, aiautoname, strlen( aiautoname ) + 1 );
	}

	trap_Cvar_Set( "cg_entityEditCounter", va( "%i",autonumber ) );

	// Open aicast file
	Q_strncpyz( aicastfilename, cgs.mapname, sizeof( aicastfilename ) );
	extptr = aicastfilename + strlen( aicastfilename ) - 4;
	if ( extptr < aicastfilename || Q_stricmp( extptr, ".bsp" ) ) {
		CG_Printf( "Unable to dump, unknown map name?\n" );
		return;
	}
	Q_strncpyz( extptr, ".ents", 6 );
	trap_FS_FOpenFile( aicastfilename, &f, FS_APPEND_SYNC );
	if ( !f ) {
		CG_Printf( "Failed to open '%s' for writing.\n", aicastfilename );
		return;
	}

	// Strip bad characters out
	for ( buffptr = ainame; *buffptr; buffptr++ )
	{
		if ( *buffptr == '\n' ) {
			*buffptr = ' ';
		} else if ( *buffptr == '"' ) {
			*buffptr = '\'';
		}
	}
	// Kill any trailing space as well
	if ( *( buffptr - 1 ) == ' ' ) {
		*( buffptr - 1 ) = 0;
	}

	// Strip bad characters out
	for ( buffptr = aitype; *buffptr; buffptr++ )
	{
		if ( *buffptr == '\n' ) {
			*buffptr = ' ';
		} else if ( *buffptr == '"' ) {
			*buffptr = '\'';
		}
	}
	// Kill any trailing space as well
	if ( *( buffptr - 1 ) == ' ' ) {
		*( buffptr - 1 ) = 0;
	}

	// Build the entity definition
	buffptr = va(   "{\n\"classname\" \"%s\"\n\"origin\" \"%i %i %i\"\n\"ainame\" \"%s\"\n\"angle\" \"%i\"\n\"spawnflags\" \"1\"\n}\n", aitype, (int) cg.snap->ps.origin[0], (int) cg.snap->ps.origin[1], (int) cg.snap->ps.origin[2], ainame, (int)cg.refdefViewAngles[YAW] );

	// And write out/acknowledge
	trap_FS_Write( buffptr, strlen( buffptr ), f );
	trap_FS_FCloseFile( f );
	CG_Printf( "%s (%s) entity dumped to '%s' (%i %i %i).\n", aitype, ainame, aicastfilename,
			   (int) cg.snap->ps.origin[0], (int) cg.snap->ps.origin[1], (int) cg.snap->ps.origin[2] );
}

/*
===================
CG_DumpLocation_f

Dump a target_location definition to a file
===================
*/
static void CG_DumpLocation_f( void ) {
	char locfilename[MAX_QPATH];
	char locname[MAX_STRING_CHARS];
	char *extptr, *buffptr;
	fileHandle_t f;

	// Check for argument
	if ( trap_Argc() < 2 ) {
		CG_Printf( "Usage: dumploc <locationname>\n" );
		return;
	}
	trap_Args( locname, sizeof( locname ) );

	// Open locations file
	Q_strncpyz( locfilename, cgs.mapname, sizeof( locfilename ) );
	extptr = locfilename + strlen( locfilename ) - 4;
	if ( extptr < locfilename || Q_stricmp( extptr, ".bsp" ) ) {
		CG_Printf( "Unable to dump, unknown map name?\n" );
		return;
	}
	Q_strncpyz( extptr, ".ents", 6 );
	trap_FS_FOpenFile( locfilename, &f, FS_APPEND_SYNC );
	if ( !f ) {
		CG_Printf( "Failed to open '%s' for writing.\n", locfilename );
		return;
	}

	// Strip bad characters out
	for ( buffptr = locname; *buffptr; buffptr++ )
	{
		if ( *buffptr == '\n' ) {
			*buffptr = ' ';
		} else if ( *buffptr == '"' ) {
			*buffptr = '\'';
		}
	}
	// Kill any trailing space as well
	if ( *( buffptr - 1 ) == ' ' ) {
		*( buffptr - 1 ) = 0;
	}

	// Build the entity definition
	buffptr = va(   "{\n\"classname\" \"target_location\"\n\"origin\" \"%i %i %i\"\n\"message\" \"%s\"\n}\n\n",
					(int) cg.snap->ps.origin[0], (int) cg.snap->ps.origin[1], (int) cg.snap->ps.origin[2], locname );

	// And write out/acknowledge
	trap_FS_Write( buffptr, strlen( buffptr ), f );
	trap_FS_FCloseFile( f );
	CG_Printf( "Entity dumped to '%s' (%i %i %i).\n", locfilename,
			   (int) cg.snap->ps.origin[0], (int) cg.snap->ps.origin[1], (int) cg.snap->ps.origin[2] );
}

/*
==============
CG_StopCamera
==============
*/
void CG_StopCamera( void ) {
	cg.cameraMode = qfalse;                 // camera off in cgame
	trap_SendClientCommand( "stopCamera" );    // camera off in game
	trap_stopCamera( CAM_PRIMARY );           // camera off in client
	trap_Cvar_Set( "cg_letterbox", "0" );

	// fade back into world
	CG_Fade( 0, 0, 0, 255, 0, 0 );
	CG_Fade( 0, 0, 0, 0, cg.time + 500, 2000 );

}

static void CG_Camera_f( void ) {
	char name[MAX_QPATH];

	trap_Argv( 1, name, sizeof( name ) );

	CG_StartCamera( name, qfalse );
}

static void CG_Fade_f( void ) {
	int r, g, b, a;
	float duration;

	if ( trap_Argc() < 6 ) {
		return;
	}

	r = atof( CG_Argv( 1 ) );
	g = atof( CG_Argv( 2 ) );
	b = atof( CG_Argv( 3 ) );
	a = atof( CG_Argv( 4 ) );

	duration = atof( CG_Argv( 5 ) ) * 1000;

	CG_Fade( r, g, b, a, cg.time, duration );
}

// NERVE - SMF
static void CG_QuickMessage_f( void ) {
	return;
}

static void CG_OpenLimbo_f( void ) {
	return;
}

static void CG_CloseLimbo_f( void ) {
	return;
}

static void CG_LimboMessage_f( void ) {
	return;
}
// -NERVE - SMF

/*
===================
CG_DumpSound_f

Places a new script speaker at the player's current origin, appends it to
sound/maps/<mapname>.sps, and starts it playing immediately in this session.

Usage: dumpsound <soundfile> [wait=N] [random=N] [volume=N] [range=N]
                  [looped=no|on|off] [broadcast=no|global|nopvs] [targetname=name]
===================
*/
static void CG_DumpSound_f( void ) {
	scriptSpeaker_t speaker;
	int             argc;
	int             i;
	char            arg[MAX_QPATH];
	char            *value;

	argc = trap_Argc();

	if ( argc < 2 ) {
		CG_Printf( "Usage: dumpsound <soundfile> [wait=N] [random=N] [volume=N] [range=N] [looped=no|on|off] [broadcast=no|global|nopvs] [targetname=name]\n" );
		return;
	}

	Com_Memset( &speaker, 0, sizeof( speaker ) );
	speaker.volume = 127;
	speaker.range  = 1250;
	VectorCopy( cg.snap->ps.origin, speaker.origin );

	Q_strncpyz( speaker.filename, CG_Argv( 1 ), sizeof( speaker.filename ) );

	for ( i = 2; i < argc; i++ ) {
		trap_Argv( i, arg, sizeof( arg ) );

		value = strchr( arg, '=' );
		if ( !value ) {
			CG_Printf( S_COLOR_YELLOW "WARNING: dumpsound ignoring malformed argument '%s' (expected key=value)\n", arg );
			continue;
		}
		*value++ = '\0';

		if ( !Q_stricmp( arg, "wait" ) ) {
			speaker.wait = atoi( value );
		} else if ( !Q_stricmp( arg, "random" ) ) {
			speaker.random = atoi( value );
		} else if ( !Q_stricmp( arg, "volume" ) ) {
			speaker.volume = atoi( value );
		} else if ( !Q_stricmp( arg, "range" ) ) {
			speaker.range = atoi( value );
		} else if ( !Q_stricmp( arg, "targetname" ) ) {
			Q_strncpyz( speaker.targetname, value, sizeof( speaker.targetname ) );
		} else if ( !Q_stricmp( arg, "looped" ) ) {
			if ( !Q_stricmp( value, "on" ) ) {
				speaker.loop      = SPKR_LOOPED_ON;
				speaker.activated = qtrue;
			} else if ( !Q_stricmp( value, "off" ) ) {
				speaker.loop = SPKR_LOOPED_OFF;
			} else if ( !Q_stricmp( value, "no" ) ) {
				speaker.loop = SPKR_NOT_LOOPED;
			} else {
				CG_Printf( S_COLOR_YELLOW "WARNING: dumpsound unknown looped value '%s' (expected no|on|off)\n", value );
			}
		} else if ( !Q_stricmp( arg, "broadcast" ) ) {
			if ( !Q_stricmp( value, "global" ) ) {
				speaker.broadcast = SPKR_GLOBAL;
			} else if ( !Q_stricmp( value, "nopvs" ) ) {
				speaker.broadcast = SPKR_NOPVS;
			} else if ( !Q_stricmp( value, "no" ) ) {
				speaker.broadcast = SPKR_LOCAL;
			} else {
				CG_Printf( S_COLOR_YELLOW "WARNING: dumpsound unknown broadcast value '%s' (expected no|global|nopvs)\n", value );
			}
		} else {
			CG_Printf( S_COLOR_YELLOW "WARNING: dumpsound ignoring unknown argument '%s'\n", arg );
		}
	}

	if ( speaker.volume < 0 ) {
		speaker.volume = 0;
	} else if ( speaker.volume > 255 ) {
		speaker.volume = 255;
	}
	if ( speaker.range < 0 ) {
		speaker.range = 0;
	}
	if ( speaker.wait < 0 ) {
		speaker.wait = 0;
	}
	if ( speaker.random < 0 ) {
		speaker.random = 0;
	}

	if ( !CG_AddScriptSpeaker( &speaker ) ) {
		return;
	}

	CG_SaveSpeakerScript();

	CG_Printf( "Placed speaker #%i '%s' at %.0f %.0f %.0f\n",
			   numScriptSpeakers - 1, speaker.filename,
			   (double) speaker.origin[0], (double) speaker.origin[1], (double) speaker.origin[2] );
}

/*
===================
CG_ListSounds_f

Lists all script speakers currently loaded for this map.
===================
*/
static void CG_ListSounds_f( void ) {
	static const char *loopedStr[]    = { "no", "on", "off" };
	static const char *broadcastStr[] = { "no", "global", "nopvs" };
	int             i;
	scriptSpeaker_t *speaker;

	if ( !numScriptSpeakers ) {
		CG_Printf( "No script speakers loaded for this map.\n" );
		return;
	}

	for ( i = 0; i < numScriptSpeakers; i++ ) {
		speaker = &scriptSpeakers[i];

		CG_Printf( "#%i: '%s' at %.0f %.0f %.0f  looped=%s broadcast=%s wait=%i random=%i volume=%i range=%i%s%s\n",
				   i, speaker->filename,
				   (double) speaker->origin[0], (double) speaker->origin[1], (double) speaker->origin[2],
				   loopedStr[speaker->loop], broadcastStr[speaker->broadcast],
				   speaker->wait, speaker->random, speaker->volume, speaker->range,
				   *speaker->targetname ? " targetname=" : "", speaker->targetname );
	}
}

/*
===================
CG_DeleteSound_f

Removes a script speaker by index (see listsounds) and re-saves the .sps file.
===================
*/
static void CG_DeleteSound_f( void ) {
	int index;

	if ( trap_Argc() != 2 ) {
		CG_Printf( "Usage: deletesound <index>  (see listsounds)\n" );
		return;
	}

	index = atoi( CG_Argv( 1 ) );

	if ( !CG_DeleteScriptSpeaker( index ) ) {
		CG_Printf( S_COLOR_RED "ERROR: no script speaker #%i\n", index );
		return;
	}

	CG_SaveSpeakerScript();

	CG_Printf( "Deleted speaker #%i\n", index );
}

/*
===================
CG_Flashlight_f

Toggles the local player's flashlight (cg_flashlight).
===================
*/
static void CG_Flashlight_f( void ) {
	qboolean on = (qboolean)( cg_flashlight.integer ? qfalse : qtrue );

	trap_Cvar_Set( "cg_flashlight", on ? "1" : "0" );
	// CG_Printf( "Flashlight %s\n", on ? "on" : "off" );

	if ( on )
		trap_S_StartLocalSound( cgs.media.flashlightOn, CHAN_LOCAL_SOUND );
	else
		trap_S_StartLocalSound( cgs.media.flashlightOff, CHAN_LOCAL_SOUND );
}

/*
===================
CG_FlashlightParseFloat

Parses one command argument as a finite float.  Returns qfalse for anything
that is not a plain number (including nan/inf) so the caller prints usage
instead of writing a bad value.
===================
*/
static qboolean CG_FlashlightParseFloat( const char *arg, float *out ) {
	float value;

	if ( !arg || !arg[0] || !Q_isanumber( arg ) ) {
		return qfalse;
	}
	value = (float)atof( arg );
	if ( value != value || value > 1.0e30f || value < -1.0e30f ) {
		return qfalse;
	}
	*out = value;
	return qtrue;
}

/*
===================
CG_FlashlightClamp
===================
*/
static float CG_FlashlightClamp( float value, float minValue, float maxValue ) {
	if ( value < minValue ) {
		return minValue;
	}
	if ( value > maxValue ) {
		return maxValue;
	}
	return value;
}

/*
===================
CG_FlashlightAngle_f

flashlight_angle [degrees]

Prints or sets the flashlight outer half angle in degrees.  0 lets the light
follow half of the camera's horizontal FOV.  Values are clamped to [0, 180];
CG_AddFlashlight still clamps the effective cone to [10, 60].
===================
*/
static void CG_FlashlightAngle_f( void ) {
	float angle;

	if ( trap_Argc() < 2 ) {
		CG_Printf( "flashlight_angle: outer half angle %.1f deg, soft edge %.2f (0 = auto from camera FOV)\n",
		           cg_flashlightCone.value, cg_flashlightConeEdge.value );
		return;
	}

	if ( !CG_FlashlightParseFloat( CG_Argv( 1 ), &angle ) ) {
		CG_Printf( "Usage: flashlight_angle [degrees]  (0 = auto from camera FOV, range 0..180)\n" );
		return;
	}

	angle = CG_FlashlightClamp( angle, 0.0f, 180.0f );
	trap_Cvar_Set( "cg_flashlightCone", va( "%f", angle ) );
	CG_Printf( "flashlight_angle: outer half angle set to %.1f deg%s\n", angle,
	           angle <= 0.0f ? " (auto: half of camera FOV)" : "" );
}

/*
===================
CG_FlashlightRange_f

flashlight_range [distance]

Prints or sets the flashlight's maximum distance.  Values are clamped to
[0, 100000]; 0 turns the light off.
===================
*/
static void CG_FlashlightRange_f( void ) {
	float range;

	if ( trap_Argc() < 2 ) {
		CG_Printf( "flashlight_range: max distance %.1f\n", cg_flashlightRange.value );
		return;
	}

	if ( !CG_FlashlightParseFloat( CG_Argv( 1 ), &range ) ) {
		CG_Printf( "Usage: flashlight_range [distance]  (range 0..100000, 0 = off)\n" );
		return;
	}

	range = CG_FlashlightClamp( range, 0.0f, 100000.0f );
	trap_Cvar_Set( "cg_flashlightRange", va( "%f", range ) );
	CG_Printf( "flashlight_range: max distance set to %.1f%s\n", range,
	           range <= 0.0f ? " (off)" : "" );
}

/*
===================
CG_FlashlightStart_f

flashlight_start [radius]

Prints or sets the radius of the flashlight cone at the light origin (world
units).  Values are clamped to [0, 10000]; 0 degenerates the cone to a pure
apex at the light origin.
===================
*/
static void CG_FlashlightStart_f( void ) {
	float startRadius;

	if ( trap_Argc() < 2 ) {
		CG_Printf( "flashlight_start: cone start radius %.2f\n", cg_flashlightStartRadius.value );
		return;
	}

	if ( !CG_FlashlightParseFloat( CG_Argv( 1 ), &startRadius ) ) {
		CG_Printf( "Usage: flashlight_start [radius]  (range 0..10000, 0 = pure cone)\n" );
		return;
	}

	startRadius = CG_FlashlightClamp( startRadius, 0.0f, 10000.0f );
	trap_Cvar_Set( "cg_flashlightStartRadius", va( "%f", startRadius ) );
	CG_Printf( "flashlight_start: cone start radius set to %.2f\n", startRadius );
}

/*
===================
CG_FlashlightOffset_f

flashlight_offset [forward] [up]

Prints or sets the flashlight origin offset from the first-person eye along the
view forward and camera up axes.  Values are clamped to [-10000, 10000].
With one argument only the forward offset changes; the up offset is kept.
===================
*/
static void CG_FlashlightOffset_f( void ) {
	int argc = trap_Argc();
	float forward, up;

	if ( argc < 2 ) {
		CG_Printf( "flashlight_offset: forward %.2f, up %.2f\n",
		           cg_flashlightOffsetForward.value, cg_flashlightOffsetUp.value );
		return;
	}

	if ( !CG_FlashlightParseFloat( CG_Argv( 1 ), &forward ) ||
	     ( argc >= 3 && !CG_FlashlightParseFloat( CG_Argv( 2 ), &up ) ) ) {
		CG_Printf( "Usage: flashlight_offset [forward] [up]  (range -10000..10000, positive = forward / up)\n" );
		return;
	}

	forward = CG_FlashlightClamp( forward, -10000.0f, 10000.0f );
	trap_Cvar_Set( "cg_flashlightOffsetForward", va( "%f", forward ) );

	if ( argc >= 3 ) {
		up = CG_FlashlightClamp( up, -10000.0f, 10000.0f );
		trap_Cvar_Set( "cg_flashlightOffsetUp", va( "%f", up ) );
		CG_Printf( "flashlight_offset: forward %.2f, up %.2f\n", forward, up );
	} else {
		CG_Printf( "flashlight_offset: forward %.2f (up unchanged: %.2f)\n",
		           forward, cg_flashlightOffsetUp.value );
	}
}

typedef struct {
	char    *cmd;
	void ( *function )( void );
} consoleCommand_t;

static consoleCommand_t commands[] = {
	// flashlight
	{"flashlight", CG_Flashlight_f},
	{"flashlight_angle", CG_FlashlightAngle_f},
	{"flashlight_range", CG_FlashlightRange_f},
	{"flashlight_start", CG_FlashlightStart_f},
	{"flashlight_offset", CG_FlashlightOffset_f},

	{"testgun", CG_TestGun_f},
	{"testmodel", CG_TestModel_f},
	{"nextframe", CG_TestModelNextFrame_f},
	{"prevframe", CG_TestModelPrevFrame_f},
	{"nextskin", CG_TestModelNextSkin_f},
	{"prevskin", CG_TestModelPrevSkin_f},
	{"viewpos", CG_Viewpos_f},
	{"+scores", CG_ScoresDown_f},
	{"-scores", CG_ScoresUp_f},
	{"+inventory", CG_InventoryDown_f},
	{"-inventory", CG_InventoryUp_f},
	//	{ "+zoom", CG_ZoomDown_f },		// (SA) zoom moved to a wbutton so server can determine weapon firing based on zoom status
	//	{ "-zoom", CG_ZoomUp_f },
	{"zoomin", CG_ZoomIn_f},
	{"zoomout", CG_ZoomOut_f},
	{"sizeup", CG_SizeUp_f},
	{"sizedown", CG_SizeDown_f},
	{"weaplastused", CG_LastWeaponUsed_f},
	{"weapnextinbank", CG_NextWeaponInBank_f},
	{"weapprevinbank", CG_PrevWeaponInBank_f},
	{"weapnext", CG_NextWeapon_f},
	{"weapprev", CG_PrevWeapon_f},
	{"weapalt", CG_AltWeapon_f},
	{"weapon", CG_Weapon_f},
	{"weaponbank", CG_WeaponBank_f},
	{"holster", CG_Holster_f},
	{"itemnext", CG_NextItem_f},
	{"itemprev", CG_PrevItem_f},
	{"item", CG_Item_f},
	{"tell_target", CG_TellTarget_f},
	{"tell_attacker", CG_TellAttacker_f},
	{"tcmd", CG_TargetCommand_f},
	{"loadhud", CG_LoadHud_f},
	{"loaddeferred", CG_LoadDeferredPlayers}, // spelling fixed (SA)
	{"camera", CG_Camera_f},				  // duffy
	{"fade", CG_Fade_f},					  // duffy
	{"loadweapons", CG_LoadWeapons_f},

	// NERVE - SMF
	{"mp_QuickMessage", CG_QuickMessage_f},
	{"OpenLimboMenu", CG_OpenLimbo_f},
	{"CloseLimboMenu", CG_CloseLimbo_f},
	{"LimboMessage", CG_LimboMessage_f},
	// -NERVE - SMF
	{"dumploc", CG_DumpLocation_f},
	{"dumpcastai", CG_DumpCastAi_f},
	{"dumpsound", CG_DumpSound_f},
	{"listsounds", CG_ListSounds_f},
	{"deletesound", CG_DeleteSound_f},
	{"+weaponwheel", CG_WeaponWheelDown_f},
	{"-weaponwheel", CG_WeaponWheelUp_f}
};

/*
=================
CG_ConsoleCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/
qboolean CG_ConsoleCommand( void ) {
	const char  *cmd;
	int i;

	cmd = CG_Argv( 0 );

	for ( i = 0 ; i < ARRAY_LEN( commands ) ; i++ ) {
		if ( !Q_stricmp( cmd, commands[i].cmd ) ) {
			commands[i].function();
			return qtrue;
		}
	}

	return qfalse;
}


/*
=================
CG_InitConsoleCommands

Let the client system know about all of our commands
so it can perform tab completion
=================
*/
void CG_InitConsoleCommands( void ) {
	int i;

	for ( i = 0 ; i < ARRAY_LEN( commands ) ; i++ ) {
		trap_AddCommand( commands[i].cmd );
	}

	//
	// the game server will interpret these commands, which will be automatically
	// forwarded to the server after they are not recognized locally
	//
	trap_AddCommand( "kill" );
	trap_AddCommand( "say" );
	trap_AddCommand( "say_team" );
	trap_AddCommand( "say_limbo" );           // NERVE - SMF
	trap_AddCommand( "tell" );
//	trap_AddCommand( "vsay" );
//	trap_AddCommand( "vsay_team" );
//	trap_AddCommand( "vtell" );
//	trap_AddCommand( "vtaunt" );
//	trap_AddCommand( "vosay" );
//	trap_AddCommand( "vosay_team" );
//	trap_AddCommand( "votell" );
	trap_AddCommand( "give" );
	trap_AddCommand( "god" );
	trap_AddCommand( "notarget" );
	trap_AddCommand( "noclip" );
	trap_AddCommand( "where" );
	trap_AddCommand( "team" );
	trap_AddCommand( "follow" );
	trap_AddCommand( "follownext" );
	trap_AddCommand( "followprev" );
	trap_AddCommand( "levelshot" );
	trap_AddCommand( "addbot" );
	trap_AddCommand( "setviewpos" );
	trap_AddCommand( "callvote" );
	trap_AddCommand( "vote" );
//	trap_AddCommand( "callteamvote" );
//	trap_AddCommand( "teamvote" );
	trap_AddCommand( "stats" );
//	trap_AddCommand( "teamtask" );
	trap_AddCommand( "loaddeferred" );        // spelling fixed (SA)

	trap_AddCommand( "startCamera" );
	trap_AddCommand( "stopCamera" );
	trap_AddCommand( "setCameraOrigin" );

	// Rafael
	trap_AddCommand( "nofatigue" );

	// NERVE - SMF
	trap_AddCommand( "setspawnpt" );
	// NERVE - SMF
}
