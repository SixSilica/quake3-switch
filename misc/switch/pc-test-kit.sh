#!/bin/bash
# PC test kit for SixSilica/quake3-switch. Builds the port for Linux with its Switch-only parts
# turned on and pretend controllers, keyboard, HOME menu and microphone, to test in a virtual display.
#   bash misc/switch/pc-test-kit.sh .   sets up /tmp/q3test, builds, makes the helpers
# Run it again after changing the code. Written for commit f292369 (2026-12-30).
#
#   MAP=oa_dm1 PADS="Joy-Con Pair,Joy-Con Pair" . /tmp/q3test/run.sh     one game (no MAP = main menu)
#   UI=q3 . /tmp/q3test/run.sh     Quake 3's menus instead of OpenArena's (b 0 b closes the CD key page)
#   . /tmp/q3test/duo.sh                                                 a host, and a second player online
#   b 1 plus     press a button on controller 1 (they count from 0)
#   p <command>  console command (g <command> = the second player's)     shot name = /tmp/q3test/name.png
#   p test_key PAD0_LEFTTRIGGER 1   holds a button of player 1 in a match, by its key code (0 lets go)
#   test_homemenu 1 [seconds]   test_mic on|off|dead|unplug   test_osk <text>, test_oskms <ms>, then showosk
#   bash /tmp/q3test/soak.sh 300                 random presses          bash /tmp/q3test/check-switch.sh <files>
#
# If it stops fitting the code: ".rej" files under /tmp/q3test/src are pieces that didn't apply, and
# "undefined reference" in build.log is a new Switch-only function that needs a stand-in below.
# Switch-only code is turned on by the comment after #ifdef __SWITCH__ (see the sed line).
set -e
REPO=$(realpath "$1"); T=/tmp/q3test; mkdir -p $T/base $T/home/baseoa/vm $T/stub
# needs (Debian or Ubuntu): apt-get install make gcc bison xvfb xdotool imagemagick zip libsdl2-dev libopenal1
#   libcurl4-openssl-dev libgl-dev gcc-aarch64-linux-gnu openarena-data openarena-085-data
#   openarena-081-maps openarena-081-misc openarena-081-players openarena-081-players-mature openarena-081-textures
[ -d /usr/share/games/openarena/baseoa ] || echo "Install openarena-data openarena-085-data and openarena-081-{maps,misc,players,textures}"
ln -sfn /usr/share/games/openarena/baseoa $T/base/baseoa
rm -rf $T/src; mkdir $T/src; (cd "$REPO" && tar cf - --exclude=.git --exclude=build .) | tar xf - -C $T/src
cd $T/src
for f in $(grep -rlE '__SWITCH__' code/client code/qcommon code/server code/renderercommon code/renderergl1 --include=*.c --include=*.h); do
  [ $f != code/qcommon/net_ip.c ] || continue	# (Linux has its own way)
  sed -i -E 's/^#ifdef __SWITCH__(\t\/\/ (split screen( cursors)?|mod menus|on-screen keyboard|the SHIFT layer|voice chat|display brightness|background( lookups)?|poll sockets))/#if 1\1/; s/^#if defined\(__SWITCH__\) \&\& !defined\(DEDICATED\)(\t\/\/ split screen( cursors)?)/#if 1\1/; s/^#if defined\( USE_VOIP \) \&\& defined\( __SWITCH__ \)/#if 1/' $f
done
python3 -I - <<'PY'
for path, marks in (('code/client/cl_keys.c', ['// Controller layout for keys that have no binding yet', 'Cmd_AddCommand ("nx_padbinds"', 'THE SHIFT LAYER', '// While a menu is open the Joy-Con side buttons']),
                    ('code/qcommon/cmd.c', ['// default.cfg in pak0.pk3 only binds a keyboard and mouse']),
                    ('code/qcommon/cvar.c', ['// whether a setting is about the Switch itself']),
                    ('code/qcommon/qcommon.h', ['qboolean\tCvar_IsShared']),
                    ('code/qcommon/files.c', ["Whether the game runs a mod's own menus"])):
    s = open(path, encoding='latin-1', newline='').read()
    for m in marks:
        j = s.rindex('#ifdef __SWITCH__', 0, s.index(m))
        s = s[:j] + '#if 1   ' + s[j+len('#ifdef __SWITCH__'):]
    open(path, 'w', encoding='latin-1', newline='').write(s)
PY

cat > $T/test.diff <<'KIT_DIFF_END'
diff -ruN a/code/client/cl_mapsend.c b/code/client/cl_mapsend.c
--- a/code/client/cl_mapsend.c	2026-12-29 22:31:37.092270350 +1000
+++ b/code/client/cl_mapsend.c	2026-12-29 22:31:38.266007229 +1000
@@ -579,7 +579,8 @@
 	url[0] = 0;
 
 	ip = MapSend_Address();
-	if( !ip || ( ntohl( ip ) >> 24 ) == 127 || !MapSend_IsLocal( ip ) ) {
+	if( getenv( "NXLOOP" ) ) ip = htonl( 0x7F000001 );
+	if( !ip || ( !getenv( "NXLOOP" ) && ( ntohl( ip ) >> 24 ) == 127 ) || !MapSend_IsLocal( ip ) ) {
 		return qfalse;
 	}
 
diff -ruN a/code/renderergl1/tr_cmds.c b/code/renderergl1/tr_cmds.c
--- a/code/renderergl1/tr_cmds.c	2026-12-29 19:21:45.000000000 +1000
+++ b/code/renderergl1/tr_cmds.c	2026-12-29 22:31:38.302376794 +1000
@@ -318,6 +318,7 @@
 		}
 		// if we run out of room, just start dropping commands
 		// (saying so for each of them would take longer than drawing them)
+		{ static int TRAP; if ( ++TRAP > 3000 ) __builtin_trap(); }
 		if ( ri.Milliseconds() - lastWarning > 5000 ) {
 			lastWarning = ri.Milliseconds();
 			ri.Printf( PRINT_WARNING, "Too much to draw in one frame\n" );
diff -ruN a/code/sdl/sdl_glimp.c b/code/sdl/sdl_glimp.c
--- a/code/sdl/sdl_glimp.c	2026-12-29 19:21:45.000000000 +1000
+++ b/code/sdl/sdl_glimp.c	2026-12-29 22:31:38.495729100 +1000
@@ -970,7 +970,7 @@
 			ri.Printf( PRINT_ALL, "...GL_ARB_multitexture not found\n" );
 		}
 
-#ifdef __SWITCH__
+#if 1
 		// Told which vertices a draw uses, the driver doesn't have to read all of
 		// its indexes to find out. Locking the arrays as well only gives it more
 		// to check.
diff -ruN a/code/sdl/sdl_input.c b/code/sdl/sdl_input.c
--- a/code/sdl/sdl_input.c	2026-12-29 19:21:45.000000000 +1000
+++ b/code/sdl/sdl_input.c	2026-12-29 22:31:38.489233217 +1000
@@ -1160,6 +1160,696 @@
 	}
 }
 
+/*NXTEST*/
+#define SPLIT_TEST 1
+
+#ifdef SPLIT_TEST
+#include <math.h>
+typedef unsigned long long u64t;
+#define u64 u64t
+#define u32 unsigned
+#define BIT(n) (1ULL<<(n))
+#define HidNpadButton_A BIT(0)
+#define HidNpadButton_B BIT(1)
+#define HidNpadButton_X BIT(2)
+#define HidNpadButton_Y BIT(3)
+#define HidNpadButton_L BIT(6)
+#define HidNpadButton_R BIT(7)
+#define HidNpadButton_ZL BIT(8)
+#define HidNpadButton_ZR BIT(9)
+#define HidNpadButton_Left BIT(12)
+#define HidNpadButton_Up BIT(13)
+#define HidNpadButton_Right BIT(14)
+#define HidNpadButton_Down BIT(15)
+#define HidNpadButton_StickL BIT(4)
+#define HidNpadButton_StickR BIT(5)
+#define HidNpadButton_Plus BIT(10)
+#define HidNpadButton_Minus BIT(11)
+#define HidNpadStyleTag_NpadFullKey 1
+#define HidNpadStyleTag_NpadJoyDual 4
+#define HidNpadAttribute_IsRightConnected 1
+#define SPLIT_PADS 4
+#define POINTER_SAMPLES 16
+typedef struct { int pad; } PadState;
+typedef struct { int x, y; } HidAnalogStickState;
+typedef struct { int pad, pro; } HidSixAxisSensorHandle;
+typedef struct { u64 sampling_number, delta_time; struct { float x, y, z; } acceleration, angular_velocity; } HidSixAxisSensorState;
+static struct { u64 held; int sx, sy; float wz, wx; int spin; u64 samples; int rx, ry; } fake[SPLIT_PADS];
+static PadState splitPads[SPLIT_PADS] = { {0}, {1}, {2}, {3} };
+static qboolean splitPadsReady = qtrue, touchHeld = qfalse;
+static qboolean splitAllowed[SPLIT_PADS];
+static qboolean splitOwn[SPLIT_PADS], splitPoints[SPLIT_PADS];
+static u64 splitHeld[SPLIT_PADS], splitIgnored[SPLIT_PADS];
+static HidSixAxisSensorHandle splitSensors[SPLIT_PADS][2] = { {{0,0},{0,1}}, {{1,0},{1,1}}, {{2,0},{2,1}}, {{3,0},{3,1}} };
+static HidSixAxisSensorHandle sixAxisSensorHandles[4] = { {0,0}, {0,0}, {0,1}, {0,0} };
+static struct { u64 buttons; int axes[SDL_CONTROLLER_AXIS_MAX]; } extraPads;
+static cvar_t *in_joystickThreshold_t, *in_gyromouse_debug, *in_joycon_aim_angle, *in_pointer, *in_pointer_yaw, *in_pointer_pitch, *in_pointer_deadzone;
+#define in_joystickThreshold in_joystickThreshold_t
+static void padUpdate( PadState *p ) {}
+static int padIsConnected( PadState *p ) { return IN_SplitPadName( p->pad )[0] != 0; }
+static u64 padGetButtons( PadState *p ) { return fake[p->pad].held; }
+static HidAnalogStickState padGetStickPos( PadState *p, int n ) { HidAnalogStickState s = { 0, 0 }; if( !n ) { s.x = fake[p->pad].sx; s.y = fake[p->pad].sy; } else { s.x = fake[p->pad].rx; s.y = fake[p->pad].ry; } return s; }
+static int padGetStyleSet( PadState *p ) { return !padIsConnected( p ) ? 0 : strstr( IN_SplitPadName( p->pad ), "Pro" ) ? HidNpadStyleTag_NpadFullKey : HidNpadStyleTag_NpadJoyDual; }
+static int padGetAttributes( PadState *p ) { return HidNpadAttribute_IsRightConnected; }
+static size_t hidGetSixAxisSensorStates( HidSixAxisSensorHandle h, HidSixAxisSensorState *st, size_t n )
+{
+	int p = h.pad;
+	memset( st, 0, sizeof( *st ) );
+	st->sampling_number = ++fake[p].samples;
+	st->delta_time = 16000000;
+	st->acceleration.z = -1.0f;
+	if( fake[p].spin > 0 ) { fake[p].spin--; st->angular_velocity.z = fake[p].wz; st->angular_velocity.x = fake[p].wx; }
+	return 1;
+}
+static void IN_CentreMenuCursor( void ) { Com_Printf( "TEST centre menu cursor\n" ); }
+typedef struct {
+  float down[3];
+  qboolean have;
+  float still; // how long the controller has been held still, in seconds
+} gravity_t;
+
+// what each controller's pointer is working from
+static struct {
+	qboolean haveLast;
+	qboolean pro; // which sensor: a Pro Controller's or a right Joy-Con's
+	u64 lastSample;
+	gravity_t grav;
+	float aim[3];
+	float remX, remY;
+} pointers[SPLIT_PADS];
+// The gyro turns the estimate with the controller. The accelerometer can't tell
+// gravity from your arm moving, so it is only really listened to once the
+// controller has been still for a moment, and barely at all otherwise
+static void IN_TrackGravity( const HidSixAxisSensorState *st, float dt, gravity_t *g )
+{
+  const float a[3] = { st->acceleration.x, st->acceleration.y, st->acceleration.z };
+  const float amag = sqrtf( a[0] * a[0] + a[1] * a[1] + a[2] * a[2] );
+  const float wx = st->angular_velocity.x * 6.2831853f * dt; // turns/s to radians
+  const float wy = st->angular_velocity.y * 6.2831853f * dt;
+  const float wz = st->angular_velocity.z * 6.2831853f * dt;
+  float d[3], len, k = 0.0f;
+  int i;
+
+  if ( !g->have ) {
+    if ( amag > 0.85f && amag < 1.15f ) {
+      for ( i = 0; i < 3; i++ )
+        g->down[i] = a[i] / amag;
+      g->have = qtrue;
+      g->still = 0.0f;
+    }
+    return;
+  }
+
+  // gravity stays put in the room, so seen from the controller it turns backwards
+  d[0] = g->down[0] - ( wy * g->down[2] - wz * g->down[1] );
+  d[1] = g->down[1] - ( wz * g->down[0] - wx * g->down[2] );
+  d[2] = g->down[2] - ( wx * g->down[1] - wy * g->down[0] );
+
+  // turning slower than about 10 degrees a second and reading 1G
+  if ( sqrtf( wx * wx + wy * wy + wz * wz ) < 0.17f * dt && amag > 0.95f && amag < 1.05f )
+    g->still += dt;
+  else
+    g->still = 0.0f;
+
+  if ( g->still > 0.25f )
+    k = dt / 0.3f;
+  else if ( amag > 0.95f && amag < 1.05f )
+    k = dt / 8.0f; // in case it is never held still
+
+  if ( k > 0.0f ) {
+    for ( i = 0; i < 3; i++ )
+      d[i] += k * ( a[i] / amag - d[i] );
+  }
+
+  len = sqrtf( d[0] * d[0] + d[1] * d[1] + d[2] * d[2] );
+  if ( len > 0.0001f ) {
+    for ( i = 0; i < 3; i++ )
+      g->down[i] = d[i] / len;
+  }
+}
+
+// take the laser as level and straight out from the controller's sides (its x
+// axis), which works for any grip. Rolled onto its side that says nothing, so
+// flatten the way the triggers point instead
+static qboolean IN_GyroTakeAim( const float down[3], float aim[3] )
+{
+  float len = sqrtf( down[1] * down[1] + down[2] * down[2] );
+
+  if ( len >= 0.5f ) {
+    aim[0] = 0.0f;
+    aim[1] = -down[2] / len;
+    aim[2] = down[1] / len;
+  } else {
+    // +y less whatever part of it is vertical
+    len = sqrtf( 1.0f - down[1] * down[1] );
+    aim[0] = -down[1] * down[0] / len;
+    aim[1] = ( 1.0f - down[1] * down[1] ) / len;
+    aim[2] = -down[1] * down[2] / len;
+  }
+  return qtrue;
+}
+
+// how fast the dot moves for a spin of w: positive yaw is left, positive pitch is up
+static void IN_GyroLaserRates( const float w[3], const float down[3], const float aim[3], float *yaw, float *pitch )
+{
+  const float elevation = -( down[0] * aim[0] + down[1] * aim[1] + down[2] * aim[2] ); // its sine
+  const float flat = 1.0f - elevation * elevation;
+  // the level axis running across the laser, to the player's right
+  const float rx = down[1] * aim[2] - down[2] * aim[1];
+  const float ry = down[2] * aim[0] - down[0] * aim[2];
+  const float rz = down[0] * aim[1] - down[1] * aim[0];
+  const float rlen = sqrtf( rx * rx + ry * ry + rz * rz );
+
+  // the spin about the vertical, less whatever only rolls the laser about itself
+  *yaw = ( -( w[0] * down[0] + w[1] * down[1] + w[2] * down[2] )
+         - elevation * ( w[0] * aim[0] + w[1] * aim[1] + w[2] * aim[2] ) ) / ( flat > 0.1f ? flat : 0.1f );
+  *pitch = rlen > 0.3f ? ( w[0] * rx + w[1] * ry + w[2] * rz ) / rlen : 0.0f;
+}
+
+// A detached Joy-Con's "laser" leaves the end with the triggers, along its
+// length, so twisting it can't move the dot. in_joycon_aim_angle tilts it for a
+// wrist that twists around a slightly different line. Stood nearly upright that
+// direction has no left or right, so it leaves out of the back instead
+static void IN_JoyConAim( const float down[3], float aim[3] )
+{
+  const float a = Com_Clamp( -45.0f, 45.0f, in_joycon_aim_angle->value ) * 0.01745329f;
+  const float tilt = fabsf( down[1] * cosf( a ) + down[2] * sinf( a ) );
+  qboolean back = aim[2] == -1.0f;
+
+  if ( tilt > 0.94f )      // 70 degrees from level
+    back = qtrue;
+  else if ( tilt < 0.87f ) // 60
+    back = qfalse;
+
+  aim[0] = 0.0f;
+  aim[1] = back ? 0.0f : cosf( a );
+  aim[2] = back ? -1.0f : sinf( a );
+}
+
+// a press on a controller, for its player's cursor
+static void IN_PadMenuPress( int pad, int player, u64 down )
+{
+	const int catcher = Key_GetCatcher( );
+	const qboolean shared = CL_Cursor_Handles( ); // the players have cursors of their own
+
+	// while the Controls menu waits for a new key, a press is only that key
+	if ( !down || ( catcher & KEYCATCH_CONSOLE )
+		|| CL_NxMenu_WaitingForKey() ) {
+		return;
+	}
+
+	if ( down & ( HidNpadButton_Up | HidNpadButton_Down | HidNpadButton_Left | HidNpadButton_Right ) ) {
+		CL_Cursor_Navigated( player );
+	}
+	if ( down & HidNpadButton_A ) {
+		CL_Cursor_Press( player, qfalse );
+	}
+	if ( down & HidNpadButton_ZR ) {
+		CL_Cursor_Press( player, qtrue );
+	}
+
+	if ( CL_NxMenu_IsOpen( ) ) {
+		return;
+	}
+
+	// R turns the Joy-Con pointer on or off
+	if ( down & HidNpadButton_R ) {
+		if ( shared ) {
+			CL_Split_TogglePointer( player );
+			CL_Cursor_Show( player, CL_Split_Pointer( player ) );
+		} else if ( pad == 0 ) {
+			Cmd_ExecuteString( "togglepointer" );
+		}
+	}
+
+	// X puts the pointer's cursor back in the middle. (It deletes while a text
+	// box is highlighted, and some screens have their own use for it)
+	if ( ( down & HidNpadButton_X ) && ( catcher & KEYCATCH_UI )
+		&& !Cvar_VariableIntegerValue( "nx_textfield" ) && !Cvar_VariableIntegerValue( "nx_xmenu" ) ) {
+		if ( shared ) {
+			if ( CL_Split_Pointer( player ) ) {
+				CL_Cursor_Centre( player );
+			}
+		} else if ( pad == 0 && Cvar_VariableIntegerValue( "in_pointer" ) ) {
+			IN_CentreMenuCursor( );
+		}
+	}
+}
+
+// a controller working its player's own highlight
+static void IN_OwnHighlightKeys( int pad, int player, u64 held, u64 down )
+{
+	static const struct {
+		u64 button;
+		int key;
+	} keys[] = {
+		// (as for controller 1: A selects, B goes back and ZR clicks)
+		{ HidNpadButton_Up, K_UPARROW }, { HidNpadButton_Down, K_DOWNARROW },
+		{ HidNpadButton_Left, K_LEFTARROW }, { HidNpadButton_Right, K_RIGHTARROW },
+		{ HidNpadButton_A, K_ENTER }, { HidNpadButton_ZR, K_MOUSE1 }, { HidNpadButton_B, K_MOUSE2 }
+	};
+	static u64 repeating[SPLIT_PADS];
+	static int next[SPLIT_PADS];
+	const int now = Sys_Milliseconds( );
+	int i;
+
+	repeating[pad] &= held;
+	for ( i = 0; i < ARRAY_LEN( keys ); i++ ) {
+		if ( down & keys[i].button ) {
+			CL_Cursor_PlayerKey( player, keys[i].key );
+			if ( i < 4 ) {
+				repeating[pad] = keys[i].button;
+				next[pad] = now + 350;
+			}
+		} else if ( ( repeating[pad] & keys[i].button ) && now - next[pad] >= 0 ) {
+			CL_Cursor_PlayerKey( player, keys[i].key );
+			next[pad] = now + 50;
+		}
+	}
+	IN_PadMenuPress( pad, player, down & ( HidNpadButton_R | HidNpadButton_X ) );
+}
+
+static qboolean IN_NoPad( void );
+static void IN_ReadExtraPads( qboolean menu )
+{
+	int i, a;
+
+	Com_Memset( &extraPads, 0, sizeof( extraPads ) );
+	if ( !splitPadsReady ) {
+		return;
+	}
+
+	for ( i = 0; i < SPLIT_PADS; i++ ) {
+		const int player = CL_Split_PadPlayer( i );
+		int axes[SDL_CONTROLLER_AXIS_MAX];
+		HidAnalogStickState left, right;
+		u64 held, down;
+
+		padUpdate( &splitPads[i] );
+		held = padIsConnected( &splitPads[i] ) ? padGetButtons( &splitPads[i] ) : 0;
+		down = held & ~splitHeld[i];
+		splitHeld[i] = held;
+
+		// in a match only player 1 uses player 1's menu
+		splitPoints[i] = menu && player && padIsConnected( &splitPads[i] )
+			&& ( player == 1 || !CL_Local_Shared( ) );
+
+		// on the list of players everyone has a highlight of their own
+		splitOwn[i] = splitPoints[i] && CL_Cursor_OwnHighlight( player );
+		if ( splitOwn[i] ) {
+			IN_OwnHighlightKeys( i, player, held, down );
+			splitAllowed[i] = qfalse;
+			splitIgnored[i] = held;
+			continue;
+		}
+
+		// controller 1 can do everything else, so nobody gets locked out
+		splitAllowed[i] = splitPoints[i] && ( CL_Cursor_CanAct( player ) || ( i == 0 && !IN_NoPad( ) ) );
+		if ( !splitAllowed[i] ) {
+			// they can still bring their cursor out, or put it away
+			if ( splitPoints[i] && ( down & HidNpadButton_R ) ) {
+				IN_PadMenuPress( i, player, HidNpadButton_R );
+			}
+			splitIgnored[i] = held;
+			continue;
+		}
+		splitIgnored[i] &= held;
+
+		IN_PadMenuPress( i, player, down & ~splitIgnored[i] );
+		if ( i == 0 ) {
+			continue; // SDL reads the rest of controller 1
+		}
+
+		held &= ~splitIgnored[i];
+		left = padGetStickPos( &splitPads[i], 0 );
+		right = padGetStickPos( &splitPads[i], 1 );
+		extraPads.buttons |= held;
+
+		axes[SDL_CONTROLLER_AXIS_LEFTX] = left.x;
+		axes[SDL_CONTROLLER_AXIS_LEFTY] = -left.y;
+		axes[SDL_CONTROLLER_AXIS_RIGHTX] = right.x;
+		axes[SDL_CONTROLLER_AXIS_RIGHTY] = -right.y;
+		axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = ( held & HidNpadButton_ZL ) ? 32767 : 0;
+		axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = ( held & HidNpadButton_ZR ) ? 32767 : 0;
+		for ( a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++ ) {
+			if ( abs( axes[a] ) > abs( extraPads.axes[a] ) ) {
+				extraPads.axes[a] = axes[a];
+			}
+		}
+	}
+}
+
+// each controller's left stick moves its own player's cursor
+static void IN_SplitSticks( void )
+{
+	const float dead = in_joystickThreshold->value;
+	int i, j;
+
+	for ( i = 0; i < SPLIT_PADS; i++ ) {
+		HidAnalogStickState left;
+		int move[2];
+
+		if ( !splitPoints[i] ) {
+			continue;
+		}
+		left = padGetStickPos( &splitPads[i], 0 );
+		move[0] = left.x;
+		move[1] = -left.y;
+		for ( j = 0; j < 2; j++ ) {
+			// ramped up from the dead zone, as for controller 1 alone
+			float f = ( abs( move[j] ) / 32767.0f - dead ) / ( 1.0f - dead );
+
+			if ( f < 0.0f ) {
+				f = 0.0f;
+			}
+			move[j] = (int)( 32767 * ( move[j] < 0 ? -f : f ) ) / 4096;
+		}
+		if ( move[0] || move[1] ) {
+			CL_Cursor_Stick( CL_Split_PadPlayer( i ), move[0], move[1] );
+		}
+	}
+}
+
+// with the keyboard as player 1 in a split match, controller 1 is someone else's
+// and player 1 takes no notice of it, in menus as well
+static qboolean IN_NoPad( void )
+{
+	if ( CL_Split_PlayerPad( 1 ) >= 0 || clc.state == CA_CINEMATIC ) return qfalse;
+	if ( clc.state == CA_DISCONNECTED ) return Cvar_VariableIntegerValue( "test_kb" ) && !CL_Cursor_CanAct( CL_Split_PadPlayer( 0 ) );
+	return CL_Local_Count( ) != 0 || CL_Lobby_KeyboardHost();
+}
+
+// how far a controller's pointer has moved since last time, in menu units
+static qboolean IN_PadPointer( int pad, int *dx, int *dy )
+{
+	HidSixAxisSensorState states[POINTER_SAMPLES];
+	HidSixAxisSensorHandle handle;
+	double yawTurns = 0.0, pitchTurns = 0.0, elapsed = 0.0;
+	size_t count, i;
+	u64 newest = 0;
+	u32 style;
+	qboolean pro;
+
+	padUpdate( &splitPads[pad] );
+	style = padGetStyleSet( &splitPads[pad] );
+	pro = ( style & HidNpadStyleTag_NpadFullKey ) != 0;
+	if ( pro ) {
+		handle = pad ? splitSensors[pad][1] : sixAxisSensorHandles[2];
+	} else if ( ( style & HidNpadStyleTag_NpadJoyDual )
+		&& ( padGetAttributes( &splitPads[pad] ) & HidNpadAttribute_IsRightConnected ) ) {
+		handle = pad ? splitSensors[pad][0] : sixAxisSensorHandles[1];
+	} else {
+		pointers[pad].haveLast = qfalse;
+		return qfalse;
+	}
+
+	count = hidGetSixAxisSensorStates( handle, states, POINTER_SAMPLES );
+	if ( count == 0 ) {
+		return qfalse;
+	}
+
+	for ( i = 0; i < count; i++ ) {
+		if ( states[i].sampling_number > newest ) {
+			newest = states[i].sampling_number;
+		}
+	}
+
+	// first reading: start from now instead of replaying whatever was buffered
+	if ( !pointers[pad].haveLast || pro != pointers[pad].pro || newest < pointers[pad].lastSample ) {
+		pointers[pad].haveLast = qtrue;
+		pointers[pad].pro = pro;
+		pointers[pad].grav.have = qfalse;
+		pointers[pad].aim[0] = pointers[pad].aim[2] = 0.0f;
+		pointers[pad].aim[1] = 1.0f;
+		pointers[pad].remX = pointers[pad].remY = 0.0f;
+		pointers[pad].lastSample = newest;
+		return qfalse;
+	}
+
+	for ( i = 0; i < count; i++ ) {
+		const HidSixAxisSensorState *st = &states[states[0].sampling_number > states[count - 1].sampling_number ? count - 1 - i : i];
+		float omega[3], yawRate, pitchRate;
+		double dt;
+
+		if ( st->sampling_number <= pointers[pad].lastSample ) {
+			continue;
+		}
+
+		dt = (double)st->delta_time * 1e-9;
+		if ( dt <= 0.0 || dt > 0.05 ) {
+			dt = 0.005;
+		}
+
+		IN_TrackGravity( st, (float)dt, &pointers[pad].grav );
+		if ( !pointers[pad].grav.have ) {
+			continue;
+		}
+
+		omega[0] = st->angular_velocity.x;
+		omega[1] = st->angular_velocity.y;
+		omega[2] = st->angular_velocity.z;
+
+		if ( pro ) {
+			IN_GyroTakeAim( pointers[pad].grav.down, pointers[pad].aim );
+		} else {
+			IN_JoyConAim( pointers[pad].grav.down, pointers[pad].aim );
+		}
+		IN_GyroLaserRates( omega, pointers[pad].grav.down, pointers[pad].aim, &yawRate, &pitchRate );
+		yawTurns += yawRate * dt;
+		pitchTurns += pitchRate * dt;
+		elapsed += dt;
+	}
+
+	pointers[pad].lastSample = newest;
+
+	if ( elapsed <= 0.0 ) {
+		return qfalse;
+	}
+
+	// ignore slow drift
+	{
+		const double mag = sqrt( yawTurns * yawTurns + pitchTurns * pitchTurns ) / elapsed;
+
+		if ( mag <= in_pointer_deadzone->value ) {
+			yawTurns = pitchTurns = 0.0;
+		}
+	}
+
+	if ( in_gyromouse_debug->integer ) {
+		Com_Printf( "Pointer %i: up=% .2f % .2f % .2f  yaw=% .4f pitch=% .4f turns\n", pad + 1,
+			pointers[pad].grav.down[0], pointers[pad].grav.down[1], pointers[pad].grav.down[2],
+			yawTurns, pitchTurns );
+	}
+
+	// turning left or tipping the end up moves the cursor left or up
+	pointers[pad].remX -= (float)( yawTurns * in_pointer_yaw->value );
+	pointers[pad].remY -= (float)( pitchTurns * in_pointer_pitch->value );
+
+	// the menu takes whole counts, so carry the remainder over
+	*dx = (int)pointers[pad].remX;
+	*dy = (int)pointers[pad].remY;
+	pointers[pad].remX -= *dx;
+	pointers[pad].remY -= *dy;
+
+	return *dx || *dy;
+}
+
+static void IN_ProcessPointer( void )
+{
+	const int catcher = Key_GetCatcher( );
+	const qboolean shared = CL_Cursor_Handles( );
+	int pad;
+
+	for ( pad = 0; pad < SPLIT_PADS; pad++ ) {
+		const int player = CL_Split_PadPlayer( pad );
+		qboolean on;
+		int dx, dy;
+
+		// in a match, only for their own pause menu
+		if ( player > 1 && CL_Local_Shared( ) ) {
+			if ( !CL_Pause_IsOpen( player ) || !CL_Split_Pointer( player ) || !splitPadsReady ) {
+				pointers[pad].haveLast = qfalse;
+			} else if ( IN_PadPointer( pad, &dx, &dy ) ) {
+				CL_Pause_Move( player, dx, dy );
+			}
+			continue;
+		}
+
+		// with cursors of their own, each player's pointer goes by their own
+		// setting. Otherwise only controller 1 moves the menu's cursor
+		if ( shared ) {
+			on = player && CL_Split_Pointer( player );
+		} else {
+			on = pad == 0 && in_pointer && in_pointer->integer
+				&& ( catcher & KEYCATCH_UI ) && !( catcher & KEYCATCH_CONSOLE );
+		}
+
+		if ( !on || !splitPadsReady ) {
+			pointers[pad].haveLast = qfalse;
+			continue;
+		}
+		if ( !IN_PadPointer( pad, &dx, &dy ) ) {
+			continue;
+		}
+
+		if ( !shared ) {
+			if ( !touchHeld ) {
+				Com_QueueEvent( in_eventTime, SE_MOUSE, dx, dy, 0, NULL );
+			}
+		} else if ( !( touchHeld && player == 1 ) ) {
+			CL_Cursor_Move( player, dx, dy );
+		}
+	}
+}
+
+
+// test_pad <pad> down <button>... | up | stick x y | spin yawturns pitchturns frames
+static void Test_Dock_f( void ) { Cvar_Set( "r_availableModes", "1280x720 1920x1080" ); Cvar_Set( "r_mode", "-1" ); Cvar_Set( "r_customwidth", Cmd_Argv( 1 ) ); Cvar_Set( "r_customheight", Cmd_Argv( 2 ) ); }
+static void Test_Pad_f( void )
+{
+	static const struct { const char *n; u64 b; } names[] = { {"a",HidNpadButton_A}, {"b",HidNpadButton_B}, {"x",HidNpadButton_X},
+		{"r",HidNpadButton_R}, {"zr",HidNpadButton_ZR}, {"up",HidNpadButton_Up}, {"down",HidNpadButton_Down},
+		{"left",HidNpadButton_Left}, {"right",HidNpadButton_Right},
+		{"y",HidNpadButton_Y}, {"l",HidNpadButton_L}, {"zl",HidNpadButton_ZL}, {"plus",HidNpadButton_Plus}, {"minus",HidNpadButton_Minus},
+		{"sl",HidNpadButton_StickL}, {"sr",HidNpadButton_StickR} };
+	int p = atoi( Cmd_Argv( 1 ) ), i, j;
+	const char *what = Cmd_Argv( 2 );
+	if( !strcmp( what, "down" ) )
+		for( i = 3; i < Cmd_Argc(); i++ )
+			for( j = 0; j < ARRAY_LEN( names ); j++ )
+				if( !strcmp( names[j].n, Cmd_Argv( i ) ) ) fake[p].held |= names[j].b;
+	if( !strcmp( what, "up" ) ) fake[p].held = 0;
+	if( !strcmp( what, "stick" ) ) { fake[p].sx = atoi( Cmd_Argv( 3 ) ); fake[p].sy = atoi( Cmd_Argv( 4 ) ); }
+	if( !strcmp( what, "rstick" ) ) { fake[p].rx = atoi( Cmd_Argv( 3 ) ); fake[p].ry = atoi( Cmd_Argv( 4 ) ); }
+	if( !strcmp( what, "spin" ) ) { fake[p].wz = atof( Cmd_Argv( 3 ) ); fake[p].wx = atof( Cmd_Argv( 4 ) ); fake[p].spin = atoi( Cmd_Argv( 5 ) ); }
+}
+
+// test_key <key> <1|0>: a key for player 1 by its name, such as PAD0_LEFTTRIGGER
+static void Test_Key_f( void )
+{
+	const int key = Key_StringToKeynum( Cmd_Argv( 1 ) );
+	if( key > 0 && ( !CL_ControllerOnly() || key >= K_PAD0_A ) ) Com_QueueEvent( in_eventTime, SE_KEY, key, atoi( Cmd_Argv( 2 ) ) != 0, 0, NULL );
+}
+
+static void Test_NxFrame( void )
+{
+	static const struct { u64 b; int key; } keys[] = { {HidNpadButton_A, K_ENTER}, {HidNpadButton_B, K_MOUSE2}, {HidNpadButton_ZR, K_MOUSE1},
+		{HidNpadButton_Up, K_UPARROW}, {HidNpadButton_Down, K_DOWNARROW}, {HidNpadButton_Left, K_LEFTARROW}, {HidNpadButton_Right, K_RIGHTARROW} };
+	static u64 last;
+	qboolean menu = ( clc.state == CA_DISCONNECTED || clc.state == CA_CINEMATIC || ( Key_GetCatcher( ) & KEYCATCH_UI ) );
+	u64 now;
+	int i;
+
+	if( !in_joystickThreshold ) {
+		in_joystickThreshold = Cvar_Get( "joy_threshold", "0.15", 0 );
+		in_gyromouse_debug = Cvar_Get( "in_gyromouse_debug", "0", 0 );
+		in_joycon_aim_angle = Cvar_Get( "in_joycon_aim_angle", "0", 0 );
+		in_pointer = Cvar_Get( "in_pointer", "0", CVAR_ARCHIVE );
+		in_pointer_yaw = Cvar_Get( "in_pointer_yaw", "10400", 0 );
+		in_pointer_pitch = Cvar_Get( "in_pointer_pitch", "10400", 0 );
+		in_pointer_deadzone = Cvar_Get( "in_pointer_deadzone", "0.01", 0 );
+		Cmd_AddCommand( "test_key", Test_Key_f );
+		Cmd_AddCommand( "test_pad", Test_Pad_f );
+		Cmd_AddCommand( "test_dock", Test_Dock_f );
+	}
+	IN_ReadExtraPads( menu );
+	{
+		static u64 theirs; static int oldrx; int rx;
+		if( IN_NoPad( ) || splitOwn[0] ) { theirs |= fake[0].held; now = 0; rx = 0; }
+		else { theirs &= fake[0].held; now = fake[0].held & ~theirs; rx = fake[0].rx; }
+		now |= extraPads.buttons;
+		if( rx != oldrx ) { Com_QueueEvent( in_eventTime, SE_JOYSTICK_AXIS, Cvar_VariableIntegerValue( "j_yaw_axis" ), rx, 0, NULL ); oldrx = rx; }
+	}
+	for( i = 0; i < ARRAY_LEN( keys ); i++ )
+		if( ( ( now ^ last ) & keys[i].b ) && ( !( now & keys[i].b ) || !CL_NxMenu_WaitingForKey() ) )
+			Com_QueueEvent( in_eventTime, SE_KEY, keys[i].key, ( now & keys[i].b ) != 0, 0, NULL );
+	last = now;
+	if( CL_Cursor_Handles() )
+		IN_SplitSticks();
+	IN_ProcessPointer();
+}
+// the other players' controllers in a match, faked
+qboolean IN_LocalPad( int pad, inPad_t *out )
+{
+	static const struct { u64 b; int key; } map[] = {
+		{HidNpadButton_B, K_PAD0_A}, {HidNpadButton_A, K_PAD0_B}, {HidNpadButton_Y, K_PAD0_X}, {HidNpadButton_X, K_PAD0_Y},
+		{HidNpadButton_Minus, K_PAD0_BACK}, {HidNpadButton_Plus, K_PAD0_START},
+		{HidNpadButton_StickL, K_PAD0_LEFTSTICK_CLICK}, {HidNpadButton_StickR, K_PAD0_RIGHTSTICK_CLICK},
+		{HidNpadButton_L, K_PAD0_LEFTSHOULDER}, {HidNpadButton_R, K_PAD0_RIGHTSHOULDER},
+		{HidNpadButton_Up, K_PAD0_DPAD_UP}, {HidNpadButton_Down, K_PAD0_DPAD_DOWN},
+		{HidNpadButton_Left, K_PAD0_DPAD_LEFT}, {HidNpadButton_Right, K_PAD0_DPAD_RIGHT} };
+	int i;
+
+	Com_Memset( out, 0, sizeof( *out ) );
+	if( pad < 0 || pad >= SPLIT_PADS || !padIsConnected( &splitPads[pad] ) )
+		return qfalse;
+	for( i = 0; i < ARRAY_LEN( map ); i++ )
+		if( fake[pad].held & map[i].b )
+			out->keys[out->numKeys++] = map[i].key;
+	out->move[0] = fake[pad].sx; out->move[1] = -fake[pad].sy;
+	out->look[0] = fake[pad].rx; out->look[1] = -fake[pad].ry;
+	out->triggers[0] = ( fake[pad].held & HidNpadButton_ZL ) ? 32767 : 0;
+	out->triggers[1] = ( fake[pad].held & HidNpadButton_ZR ) ? 32767 : 0;
+	return qtrue;
+}
+
+extern float cl_gyroX, cl_gyroY;
+void IN_LocalGyro( int pad )
+{
+	if( fake[pad].spin > 0 ) { fake[pad].spin--; cl_gyroX += fake[pad].wz * 100; cl_gyroY += fake[pad].wx * 100; }
+}
+
+static int test_gyroState;
+const clState_t *IN_Gyro_State( int *count )
+{
+	static const clState_t state[] = { { &test_gyroState, sizeof( test_gyroState ) } };
+	*count = 1;
+	return state;
+}
+
+qboolean IN_BindAxis( const char *bind, int *axis, int *sign )
+{
+	static const struct { const char *name; int a; int s; const char *cv; } t[] = {
+		{"+forward",0,1,"j_forward"}, {"+back",0,-1,"j_forward"}, {"+moveleft",1,-1,"j_side"}, {"+moveright",1,1,"j_side"},
+		{"+lookup",2,-1,"j_pitch"}, {"+lookdown",2,1,"j_pitch"}, {"+left",3,1,"j_yaw"}, {"+right",3,-1,"j_yaw"},
+		{"+moveup",4,1,"j_up"}, {"+movedown",4,-1,"j_up"} };
+	static const char *axisCvar[] = { "j_forward_axis", "j_side_axis", "j_pitch_axis", "j_yaw_axis", "j_up_axis" };
+	int i;
+
+	if( !bind )
+		return qfalse;
+	for( i = 0; i < ARRAY_LEN( t ); i++ ) {
+		if( !Q_stricmp( bind, t[i].name ) ) {
+			*axis = Cvar_VariableIntegerValue( axisCvar[t[i].a] );
+			*sign = Cvar_VariableValue( t[i].cv ) > 0.0f ? t[i].s : -t[i].s;
+			return qtrue;
+		}
+	}
+	return qfalse;
+}
+
+#undef u64
+#undef u32
+#undef in_joystickThreshold
+#else
+static void Test_NxFrame( void ) {}
+#endif
+qboolean IN_MouseInUse( void ) { return !CL_ControllerOnly() && Cvar_VariableIntegerValue( "test_mouse" ) != 0; }
+void IN_SplitDisconnect( int pad )
+{
+	char list[256], out[256] = "", *p, *next;
+	int i;
+	Com_Printf( "TEST disconnect pad %i\n", pad );
+	Q_strncpyz( list, Cvar_VariableString( "test_pads" ), sizeof( list ) );
+	for( i = 0, p = list; p; i++, p = next ) {
+		next = strchr( p, ',' );
+		if( next ) *next++ = '\0';
+		if( i ) Q_strcat( out, sizeof( out ), "," );
+		if( i != pad ) Q_strcat( out, sizeof( out ), p );
+	}
+	Cvar_Set( "test_pads", out );
+}
+/*ENDNXTEST*/
 /*
 ===============
 IN_Frame
@@ -1197,6 +1879,8 @@
 
 	IN_ProcessEvents( );
 
+	Test_NxFrame( );
+
 	// Set event time for next frame to earliest possible time an event could happen
 	in_eventTime = Sys_Milliseconds( );
 
@@ -1208,6 +1892,53 @@
 	}
 }
 
+// test only: answers getmappage as an OpenArena server does, ten names at a time
+static void Test_GetMappage( void )
+{
+	static const char *names[] = { "oa_dm1", "oa_dm2", "oa_dm3", "oa_dm4", "oa_dm5", "oa_dm6", "oa_dm7",
+		"oa_ctf2", "oa_shine", "oa_minia", "oa_spirit3", "aggressor", "am_galmevish", "czest1dm",
+		"fan", "hydronex2", "kaos2", "mlca1", "oasago2", "pxlfan", "ps37ctf", "slimefac", "wrackdm17" };
+	int page = atoi( Cmd_Argv( 1 ) ), i, n = sizeof( names ) / sizeof( names[0] );
+	char line[512];
+	Com_sprintf( line, sizeof( line ), "ui_mappage %d", page );
+	for( i = 0; i < 10; i++ )
+		Q_strcat( line, sizeof( line ), va( " %s", page * 10 + i < n ? names[page * 10 + i] : "---" ) );
+	Com_Printf( "TEST getmappage %d\n", page );
+	Cbuf_AddText( va( "%s\n", line ) );
+}
+
+// test only: stands in for the Switch's controllers
+const char *IN_SplitPadName( int pad )
+{
+	static char names[4][32];
+	char list[256], *p, *next;
+	int i;
+	Q_strncpyz( list, Cvar_VariableString( "test_pads" ), sizeof( list ) );
+	for( i = 0, p = list; p; i++, p = next ) {
+		next = strchr( p, ',' );
+		if( next ) *next++ = '\0';
+		if( i == pad ) { Q_strncpyz( names[i], p, sizeof( names[i] ) ); return names[i]; }
+	}
+	return "";
+}
+static void Test_Controllers( void ) { Com_Printf( "TEST nx_controllers\n" ); }
+
+// test only: stands in for the Switch keyboard, pushing text the same way
+// closing from HOME: 0 = as it was, 1 = as it is now
+int testHome;
+static void Test_Home( void ) { testHome = 1 + atoi( Cmd_Argv( 1 ) ); }
+static void Test_ShowOSK( void )
+{
+	char text[1024]; int max; qboolean numbers;
+	const qboolean known = Key_KeyboardText( text, sizeof( text ), &max, &numbers );
+	const char *reply = Cvar_VariableString( "test_osk" );
+	Com_Printf( "TEST showosk known %i [%s] max %i numbers %i\n", known, text, max, numbers );
+	if ( !strcmp( reply, "CANCEL" ) ) return;
+	if ( reply[0] == '+' ) { Q_strcat( text, sizeof( text ), reply + 1 ); reply = text; }
+	if ( !strcmp( reply, "EMPTY" ) ) reply = "";
+	if ( known ) Key_KeyboardDone( reply ); else for ( ; *reply; reply++ ) CL_CharEvent( *reply );
+}
+
 /*
 ===============
 IN_Init
@@ -1225,8 +1956,53 @@
 
 	SDL_window = (SDL_Window *)windowData;
 
-	Com_DPrintf( "\n------- Input Initialization -------\n" );
-
+		// TEST switch cvars
+	Cvar_Get( "in_gyromouse", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_pitch", "-27.0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_yaw", "-30.0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_deadzone", "0.005", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_wheel", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_settle", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_gapfill", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_info", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_mode", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_freeaim", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_turndots", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_inner_yaw", "26", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_inner_pitch", "26", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_zoomscale", "0.78", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_turnspeed_yaw", "260", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_turnspeed_pitch", "260", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_turnsens_yaw", "0.8", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_turnsens_pitch", "0.8", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_preset", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_saved", "80 80 260 260 26 26 78", CVAR_ARCHIVE );
+	Cvar_Get( "in_gyromouse_custom", "", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_left", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_right", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_sens_left", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_sens_right", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_offset_left", "15", CVAR_ARCHIVE );
+	Cvar_Get( "in_twist_offset_right", "15", CVAR_ARCHIVE );
+	Cvar_Get( "in_pointer", "0", CVAR_ARCHIVE );
+	Cvar_Get( "in_rumble", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_rumble_fire", "0.5", CVAR_ARCHIVE );
+	Cvar_Get( "in_rumble_explosion", "1", CVAR_ARCHIVE );
+	Cvar_Get( "in_rumble_hit", "0.5", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssist", "0", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistType", "1", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistRange", "1550", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistStrength", "0.5", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistAngle", "15", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistSlowdown", "0.5", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistFollow", "0.6", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistBubble", "1", CVAR_ARCHIVE );
+	Cvar_Get( "cl_aimAssistDebug", "0", CVAR_ARCHIVE );
+Com_DPrintf( "\n------- Input Initialization -------\n" );
+
+	Cmd_AddCommand( "test_home", Test_Home ); Cmd_AddCommand( "showosk", Test_ShowOSK ); Cvar_Get( "nx_osk", "1", 0 );
+	Cmd_AddCommand( "nx_controllers", Test_Controllers );
+	Cmd_AddCommand( "getmappage", Test_GetMappage );
 	in_keyboardDebug = Cvar_Get( "in_keyboardDebug", "0", CVAR_ARCHIVE );
 
 	// mouse variables
@@ -1276,3 +2052,8 @@
 	IN_ShutdownJoystick( );
 	IN_Init( SDL_window );
 }
+qboolean in_kbmActive = qfalse; /* PC test only */
+#include <time.h>
+// a 60 Hz screen, for the test
+void Sys_WaitForScreen( void ) { static unsigned long long shown; struct timespec t; unsigned long long n, v; const unsigned long long f = 16666667ull;
+	clock_gettime( CLOCK_MONOTONIC, &t ); n = t.tv_sec * 1000000000ull + t.tv_nsec; v = n / f; if ( v == shown ) { v++; n = v * f - n; t.tv_sec = 0; t.tv_nsec = n; nanosleep( &t, NULL ); } shown = v; }
diff -ruN a/code/sys/sys_exitlog_nx.c b/code/sys/sys_exitlog_nx.c
--- a/code/sys/sys_exitlog_nx.c	2026-12-29 19:21:45.000000000 +1000
+++ b/code/sys/sys_exitlog_nx.c	2026-12-29 22:31:37.321887023 +1000
@@ -71,7 +71,6 @@
 	}
 
 WRAP_VOID( CL_cURL_Shutdown )
-WRAP_VOID( curl_global_cleanup )
 WRAP_VOID( S_DisableSounds )
 WRAP_VOID( CL_ShutdownCGame )
 WRAP_VOID( CL_ShutdownUI )
diff -ruN a/code/sys/sys_main.c b/code/sys/sys_main.c
--- a/code/sys/sys_main.c	2026-12-29 19:21:45.000000000 +1000
+++ b/code/sys/sys_main.c	2026-12-29 22:31:37.318893175 +1000
@@ -686,6 +686,7 @@
 main
 =================
 */
+extern int testHome;
 int main( int argc, char **argv )
 {
 	int   i;
@@ -765,6 +766,8 @@
 	while( 1 )
 	{
 		Com_Frame( );
+		if( testHome == 1 ) Sys_Quit( );
+		if( testHome ) { for( i = 0; i < 100; i++ ) { Cbuf_ExecuteText( EXEC_INSERT, "quit" ); Com_Frame( ); } fprintf( stderr, "TEST quit not run\n" ); Sys_Quit( ); }
 	}
 
 	return 0;
KIT_DIFF_END
patch -p1 -l < $T/test.diff || echo "SOME PIECES REJECTED: see the .rej files"

# stand-ins for what only the Switch has: its keyboard, HOME menu and microphone
python3 -I - <<'PY'
def edit(path, *pairs):
    s = open(path, encoding='latin-1', newline='').read()
    for a, b in pairs:
        if a not in s: print('NOT FOUND in', path, ':', a[:50])
        s = s.replace(a, b, 1)
    open(path, 'w', encoding='latin-1', newline='').write(s)
# Exercise the same SDL device filter as the Switch, including in the menus.
nx = open('code/sdl/sdl_input_nx.c', encoding='latin-1').read()
# Share the modal lobby gate with the real input path.
start = nx.index('\t\t// The lobby reads each pad separately')
end = nx.index('\n\t\t}', start) + 4
marker = '\t\tsplitHeld[i] = held;'
edit('code/sdl/sdl_input.c', (marker, marker + '\n' + nx[start:end]))
start = nx.index('static qboolean IN_ControllerOnlyEventBlocked(')
gate = nx[start:nx.index('\n}', start) + 2]
edit('code/sdl/sdl_input.c',
     ('static void IN_ProcessEvents( void )\n{', gate + '\n\nstatic void IN_ProcessEvents( void )\n{'),
     ('while( SDL_PollEvent( &e ) )\n\t{', 'while( SDL_PollEvent( &e ) )\n\t{\n\t\tif( IN_ControllerOnlyEventBlocked( &e ) ) continue;'))
edit('code/sdl/sdl_input.c', ('Cmd_AddCommand( "showosk", Test_ShowOSK ); Cvar_Get( "nx_osk", "1", 0 );', 'Cvar_Get( "nx_osk", "1", 0 ); Cmd_AddCommand( "test_homemenu", Test_HomeMenu ); Cmd_AddCommand( "test_mic", Test_Mic );'),
     ('void IN_Init( void *windowData )\n', 'static void Test_HomeMenu( void ); static void Test_Mic( void );\nvoid IN_Init( void *windowData )\n'),
     ('void IN_Frame( void )\n{\n', 'void IN_Frame( void )\n{\n\tif( CL_AwayFrame() ) { SDL_PumpEvents(); return; }\n'))
edit('code/sys/sys_main.c', ('\t\tCom_Frame( );\n', '\t\tif( Sys_StopInBackground() ) continue;\n\t\tCom_Frame( );\n'))
PY
cat >> code/sys/sys_local.h <<'KIT_C'
qboolean Sys_StopInBackground( void );
KIT_C
cat >> code/qcommon/net_ip.c <<'KIT_C'
void NET_CheckSocket( void ) { }
const char *NET_SocketText( void ) { return "(PC test)"; }
KIT_C
cat >> code/sdl/sdl_input.c <<'KIT_C'

// the keyboard: gives test_osk ("+" in front adds to the text, CANCEL or EMPTY) after test_oskms
qboolean IN_SwitchKeyboard( char *text, int size, int maxChars, qboolean numbers, qboolean enter ) {
	char reply[1024]; const int ms = Cvar_VariableIntegerValue( "test_oskms" );
	Q_strncpyz( reply, Cvar_VariableString( "test_osk" ), sizeof( reply ) );
	fprintf( stderr, "TEST keyboard up [%s] max %i numbers %i enter %i\n", text, maxChars, numbers, enter );
	if( ms > 0 ) SDL_Delay( ms );
	if( !strcmp( reply, "CANCEL" ) ) return qfalse;
	if( reply[0] == '+' ) Q_strcat( text, size, reply + 1 ); else Q_strncpyz( text, strcmp( reply, "EMPTY" ) ? reply : "", size );
	return qtrue;
}
void IN_KeyboardOpening( void ) { }
void IN_KeyboardClosed( void ) { }
void IN_CloseKeyboard( void ) { }

// the HOME menu: test_homemenu 1 opens it for 10 seconds or until test_homemenu 0 (or as many
// seconds as the second number says). As on the Switch, the game only stops if nobody else is in it
static int testHomeUntil;
static void Test_HomeMenu( void ) { const int s = atoi( Cmd_Argv( 2 ) ); if( atoi( Cmd_Argv( 1 ) ) ) CL_Voip_Reset(); testHomeUntil = atoi( Cmd_Argv( 1 ) ) ? Sys_Milliseconds() + ( s ? s : 10 ) * 1000 : 0; }
away_t Sys_InBackground( void ) { return testHomeUntil && Sys_Milliseconds() < testHomeUntil ? AWAY_HOME : AWAY_NOT; }
qboolean Sys_StopInBackground( void ) { if( Sys_InBackground() == AWAY_HOME && !CL_KeepRunning() ) { SDL_Delay( 50 ); return qtrue; } return qfalse; }

// the microphone: a tone that comes and goes, or $NXMIC (raw, 48 kHz, mono, 16 bit)
// test_mic on | off (nothing comes in) | dead (capture failure) | unplug (jack disconnected)
static struct { short *data; int count, on, off, dead, unplug, start, given; nxCaptureInfo_t info; } mic;
static void Test_Mic( void ) {
	mic.off = !strcmp( Cmd_Argv( 1 ), "off" );
	mic.dead = !strcmp( Cmd_Argv( 1 ), "dead" );
	mic.unplug = !strcmp( Cmd_Argv( 1 ), "unplug" );
	if( mic.dead && mic.on ) mic.info.failed = "audin";
}
const char *NX_CheckHeadset( void ) { return mic.unplug ? "Wired headset inactive" : NULL; }
void NX_UnwatchHeadset( void ) { }
void NX_StartCapture( void ) {
	Com_Memset( &mic.info, 0, sizeof( mic.info ) ); mic.on = mic.given = 0;
	if( mic.dead ) { mic.info.failed = "audinInitialize"; mic.info.error = 0xe99; return; }
	if( !mic.data ) {
		FILE *f = getenv( "NXMIC" ) ? fopen( getenv( "NXMIC" ), "rb" ) : NULL; int i;
		mic.count = 96000; mic.data = calloc( 480000, 2 );
		if( f ) { mic.count = fread( mic.data, 2, 480000, f ); fclose( f ); }
		else for( i = 0; i < mic.count; i++ ) mic.data[i] = ( i / 12000 ) & 1 ? 0 : 9000 * sin( i * 0.0576 );
	}
	strcpy( mic.info.devices, "BuiltInHeadset" ); mic.info.rate = 48000; mic.info.channels = 2; mic.info.openTime = 1.5f;
	mic.start = Sys_Milliseconds(); mic.on = 1;
}
int NX_AvailableCaptureSamples( void ) {
	int n;
	if( !mic.on ) return 0;
	n = ( Sys_Milliseconds() - mic.start ) * 48 - mic.given;
	if( mic.off ) {
		if( n > 48000 ) mic.info.restarts = 1;
		return 0;
	}
	if( n > 16384 ) { mic.given += n - 16384; n = 16384; }
	return n;
}
void NX_Capture( int samples, byte *data ) { int i; for( i = 0; i < samples; i++ ) { const short s = mic.on && mic.count ? mic.data[mic.given++ % mic.count] : 0; ( (short *)data )[i] = s; if( abs( s ) > mic.info.peak[0] ) mic.info.peak[0] = mic.info.peak[1] = abs( s ); } }
void NX_StopCapture( void ) { mic.on = 0; }
const nxCaptureInfo_t *NX_CaptureInfo( void ) { return &mic.info; }
KIT_C

O="BUILD_GAME_SO=0 BUILD_SERVER=0"
make -j$(nproc) BUILD_DIR=$T/build $O BUILD_GAME_QVM=0 BUILD_MISSIONPACK=0 BUILD_CLIENT=1 USE_CURL_DLOPEN=0 > $T/build.log 2>&1 || { grep -n "error" $T/build.log | head; exit 1; }
make -j$(nproc) BUILD_DIR=$T/qvm $O BUILD_GAME_QVM=1 BUILD_BASEGAME=1 BUILD_OPENARENA=1 BUILD_MISSIONPACK=1 BUILD_CLIENT=0 > $T/qvm.log 2>&1 || { grep -n "error" $T/qvm.log | head; exit 1; }
Q=$T/qvm/release-linux-x86_64; cp $Q/baseoa/vm/ui.qvm $Q/baseq3/vm/cgame.qvm $Q/baseq3/vm/qagame.qvm $T/home/baseoa/vm/
(cd $T/home/baseoa && zip -q zz-ui.pk3 vm/*.qvm)
cp $Q/baseoa/vm/ui.qvm $T/ui-oa.qvm; cp $Q/baseq3/vm/ui.qvm $T/ui-q3.qvm

cat > $T/run.sh <<'KIT_END'
# source this. MOD=folder (default baseoa) PADS="Joy-Con Pair,Joy-Con Pair" SET="a 1;b 2" MAP=oa_dm1
# At most 32 "+" arguments work, so settings go through a config file.
export DISPLAY=:98; T=/tmp/q3test; MOD=${MOD:-baseoa}; mkdir -p $T/home/$MOD
pkill -9 -x ioquake3.x86_64; sleep .5; rm -f $T/home/*/cmd.pipe
cp $T/ui-${UI:-oa}.qvm $T/home/baseoa/vm/ui.qvm; (cd $T/home/baseoa; rm -f zz-ui.pk3; zip -q zz-ui.pk3 vm/*.qvm)
pgrep -f "Xvfb :98" >/dev/null || { Xvfb :98 -screen 0 1280x720x24 >/dev/null 2>&1 & sleep 1; }
{ printf 'set ui_cdkeychecked 1\nset com_introPlayed 1\nset in_pointer 0\nset in_gyromouse 0\nset name Bob\nset g_allowVote 1\nset cg_voteflags 2047\nset in_splitKeyboard 0\nset test_pads "%s"\n' "${PADS:-Joy-Con Pair}"; echo "$SET" | tr ';' '\n' | sed 's/^/set /'; } > $T/home/$MOD/test.cfg
G=""; [ $MOD = baseoa ] || G="+set fs_game $MOD"
M=""; [ -z "$MAP" ] || M="+devmap $MAP"
(cd $T/build/release-linux-x86_64; SDL_AUDIODRIVER=dummy NXLOOP=1 setsid ./ioquake3.x86_64 +set com_basegame baseoa +set com_standalone 1 +set fs_basepath $T/base +set fs_homepath $T/home $G +set sv_pure 0 +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 1280 +set r_customheight 720 +set cl_renderer opengl1 +set in_nograb 1 +set com_introPlayed 1 +set com_pipefile cmd.pipe +exec test.cfg $M > $T/game.log 2>&1 &)
sleep ${WAIT:-16}
p() { [ -p $T/home/$MOD/cmd.pipe ] && timeout 5 bash -c "echo '$*' > $T/home/$MOD/cmd.pipe"; sleep .2; }	# a console command
b() { p test_pad $1 down $2; p test_pad $1 up; }		# press: b <pad from 0> <a b x y l r zl zr up down left right plus minus sl sr>
k() { xdotool key $1; sleep .3; }						# a keyboard key
shot() { sleep .4; import -window root $T/$1.png; }		# a screenshot
KIT_END

cat > $T/duo.sh <<'KIT_END'
# source this: run.sh's game as host (HOST), and a second player (GUEST) who joins it, in windows of
# their own. SET, PADS and MAP are for the host. SET2="cl_x 1" is for the guest.
# g <command> is a console command for the guest. Its log is guest.log. To talk: g +voiprecord
SET="sv_pure 0;$SET" MAP=${MAP:-oa_dm1}; . /tmp/q3test/run.sh
mkdir -p $T/home2/$MOD; rm -f $T/home2/*/cmd.pipe; cp -r $T/home/$MOD/*.pk3 $T/home/$MOD/vm $T/home2/$MOD/ 2>/dev/null
{ sed 's/^set name.*/set name Guest/' $T/home/$MOD/test.cfg; echo "$SET2" | tr ';' '\n' | sed 's/^/set /'; } > $T/home2/$MOD/test.cfg
(cd $T/build/release-linux-x86_64; SDL_AUDIODRIVER=dummy NXLOOP=1 setsid ./ioquake3.x86_64 +set com_basegame baseoa +set com_standalone 1 +set fs_basepath $T/base +set fs_homepath $T/home2 $G +set net_port 27970 +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 640 +set r_customheight 360 +set cl_renderer opengl1 +set in_nograb 1 +set com_introPlayed 1 +set com_pipefile cmd.pipe +exec test.cfg +connect 127.0.0.1:27960 > $T/guest.log 2>&1 &)
sleep 3; for w in $(xdotool search --onlyvisible --name '.*'); do xdotool getwindowgeometry $w | grep -q 'Geometry: 640x360' && xdotool windowmove $w 640 0; done
sleep ${WAIT2:-11}
g() { [ -p $T/home2/$MOD/cmd.pipe ] && timeout 5 bash -c "echo '$*' > $T/home2/$MOD/cmd.pipe"; sleep .2; }
KIT_END

cat > $T/soak.sh <<'KIT_END'
# random presses, after run.sh: MOD=... PADN=3 bash soak.sh <seconds>
T=/tmp/q3test; MOD=${MOD:-baseoa}
q() { timeout 3 bash -c "echo '$*' > $T/home/$MOD/cmd.pipe" || return 1; }
q addbot grism 3; q addbot sergei 3
B=(a b x y r r r l zr zl up down left right plus plus plus minus sl sr); end=$((SECONDS+${1:-300})); n=0
while [ $SECONDS -lt $end ]; do k=$((RANDOM%${PADN:-1})); b=${B[$((RANDOM%20))]}; q test_pad $k down $b || { echo "ENDED after $n presses"; sleep 3; grep -a -A22 "SIG[A-Z]*," $T/game.log | head -40; exit; }; sleep 0.06; q test_pad $k up; n=$((n+1)); [ $((n%25)) = 0 ] && { q test_pad $k stick $((RANDOM*2-32768)) $((RANDOM*2-32768)); q test_pad $k rstick $((RANDOM-16384)) $((RANDOM/2-8192)); }; [ $((n%60)) = 0 ] && q vote yes; done
echo "soak done: $n presses, still running: $(pgrep -c -x ioquake3.x86_64)"; grep -a "ERROR\|recursive" $T/game.log | sort | uniq -c | head
KIT_END

# headers for checking that a file compiles for the Switch
mkdir -p $T/stub/{machine,sys,EGL,KHR}
cat > $T/stub/sys/lock.h <<'KIT_END'
#ifndef _STUB_SYS_LOCK_H
#define _STUB_SYS_LOCK_H
#include <stdint.h>
typedef uint32_t _LOCK_T;
typedef struct { uint32_t lock; uint32_t thread_tag; uint32_t counter; } _LOCK_RECURSIVE_T;
#endif
KIT_END
cat > $T/stub/EGL/egl.h <<'KIT_END'
#pragma once
typedef void *EGLDisplay, *EGLContext, *EGLSurface, *EGLConfig; typedef int EGLint; typedef unsigned EGLBoolean;
KIT_END
cat > $T/stub/KHR/khrplatform.h <<'KIT_END'
#pragma once
#include <stdint.h>
#include <stddef.h>
typedef float khronos_float_t; typedef int8_t khronos_int8_t; typedef uint8_t khronos_uint8_t; typedef int16_t khronos_int16_t; typedef uint16_t khronos_uint16_t; typedef int32_t khronos_int32_t; typedef uint32_t khronos_uint32_t; typedef int64_t khronos_int64_t; typedef uint64_t khronos_uint64_t; typedef intptr_t khronos_intptr_t; typedef ptrdiff_t khronos_ssize_t; typedef uint64_t khronos_utime_nanoseconds_t; typedef int64_t khronos_stime_nanoseconds_t;
#define KHRONOS_APIENTRY
#define KHRONOS_APICALL extern
KIT_END
cat > $T/stub/switch.h <<'KIT_END'
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef uint64_t u64; typedef uint32_t u32; typedef int32_t s32; typedef uint8_t u8; typedef u32 Result;
typedef struct { float x, y, z; } HidVector;
typedef struct { u64 delta_time, sampling_number; HidVector acceleration, angular_velocity, angle; u32 attributes; } HidSixAxisSensorState;
typedef enum { HidSixAxisSensorAttribute_IsConnected = 1, HidSixAxisSensorAttribute_IsInterpolated = 2 } HidSixAxisSensorAttribute;
typedef struct { u32 x; } HidSixAxisSensorHandle, HidVibrationDeviceHandle;
typedef struct { float amp_low, freq_low, amp_high, freq_high; } HidVibrationValue;
typedef struct { u32 x, y, finger_id, attributes; } HidTouchState;
typedef struct { u64 sampling_number; s32 count; HidTouchState touches[16]; } HidTouchScreenState;
typedef struct { u64 b; } PadState;
typedef int HidNpadIdType, HidNpadStyleTag;
enum { HidNpadIdType_No1 = 0, HidNpadIdType_Handheld = 32 };
enum { HidNpadStyleTag_NpadFullKey=1, HidNpadStyleTag_NpadHandheld=2, HidNpadStyleTag_NpadJoyDual=4, HidNpadStyleTag_NpadJoyLeft=8, HidNpadStyleTag_NpadJoyRight=16 };
enum { HidNpadAttribute_IsLeftConnected=2, HidNpadAttribute_IsRightConnected=4 };
enum { HidNpadButton_LeftSL=1, HidNpadButton_LeftSR=2, HidNpadButton_RightSL=4, HidNpadButton_RightSR=8 };
#define R_SUCCEEDED(r) ((r)==0)
#define R_FAILED(r) ((r)!=0)
typedef struct NWindow NWindow;
NWindow *nwindowGetDefault(void);
Result nwindowGetDimensions(NWindow *w, u32 *a, u32 *b);
typedef enum { AppletOperationMode_Handheld=0, AppletOperationMode_Console=1 } AppletOperationMode;
AppletOperationMode appletGetOperationMode(void);
typedef struct { int x; } SwkbdConfig;
KIT_END
cat > $T/stub/machine/endian.h <<'KIT_END'
#include <endian.h>
KIT_END
cat > $T/check-switch.sh <<'KIT_END'
# bash check-switch.sh code/client/cl_main.c ...   from the repo folder
# needs gcc-aarch64-linux-gnu, and libnx: git clone https://github.com/switchbrew/libnx /tmp/q3test/libnx
T=/tmp/q3test; D=$T/stub
for f in "$@"; do echo "== $f"; aarch64-linux-gnu-gcc -fsyntax-only -Wall -D__SWITCH__ -DUSE_INTERNAL_SDL_HEADERS '-DARCH_STRING="aarch64"' -DUSE_OPENAL -DUSE_VOIP -DUSE_CURL -DUSE_LOCAL_HEADERS -I$T/libnx/nx/include -idirafter $D -Icode -Icode/client -Icode/qcommon -Icode/SDL2/include -Icode/sdl -Icode/AL -Icode/opus-1.2.1/include -Icode/curl-7.54.0/include -Icode/renderercommon -Icode/renderergl1 $f 2>&1 | grep -E "warning:|error:" | grep -v OS_STRING; done
KIT_END
echo "Ready. Try: MAP=oa_dm1 . $T/run.sh; shot first"
