/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original game.c input math, shared by the real loop and Linux controls. */
// Face buttons for the game's player actions.
#define BUTTON_JUMP     KEY_B
#define BUTTON_ATTACK   KEY_Y
#define BUTTON_BACKFLIP KEY_A
#define BUTTON_SPECIAL  KEY_X // (the pad's top face button, as in the game)
#define BUTTON_TAUNT    KEY_L

// The game reads the movement stick through FNA's circular dead zone, then counts each direction once
// its axis passes 0.5 (the player input actions' dead zone); "just pressed" is an axis passing it this
// frame. The Circle Pad stands in for the stick.
#define STICK_RANGE 156.0f
#define FNA_STICK_DEAD_ZONE (7849.0f / 32768.0f)
#define STICK_ACTION_DEAD_ZONE 0.5f

static float signf(float v) { return (float)((v > 0) - (v < 0)); }

static void readStickPosition(circlePosition cp, float* x, float* y)
{
	float sx = cp.dx / STICK_RANGE, sy = cp.dy / STICK_RANGE;
	float len = sqrtf(sx * sx + sy * sy);
	if (len <= FNA_STICK_DEAD_ZONE) {
		*x = *y = 0;
		return;
	}
	float k = fminf((len - FNA_STICK_DEAD_ZONE) / (1 - FNA_STICK_DEAD_ZONE), 1) / len;
	*x = sx * k;
	*y = sy * k;
}

static void readStick(float* x, float* y)
{
	circlePosition cp;
	hidCircleRead(&cp);
	readStickPosition(cp, x, y);
}

// InputManagerBase.GetDirectionFromStick for one axis.
static float stickAxis(float v, float old, bool justPressed)
{
	const float t = STICK_ACTION_DEAD_ZONE;
	if (v < -t) {
		if (!justPressed || signf(v) != (old > -t ? 0 : signf(old)))
			return v;
	} else if (v > t && (!justPressed || signf(v) != (old < t ? 0 : signf(old)))) {
		return v;
	}
	return 0;
}

// A frame's input from its buttons (held, down) and circle pad (readStick's)
static PlayerInput inputFrom(u32 held, u32 down, float sx, float sy, float* oldStickX, float* oldStickY)
{
	PlayerInput in = { 0 };
	in.analogX = stickAxis(sx, *oldStickX, false);
	in.analogY = stickAxis(sy, *oldStickY, false);
	in.analogPressedX = stickAxis(sx, *oldStickX, true);
	in.analogPressedY = stickAxis(sy, *oldStickY, true);
	*oldStickX = sx;
	*oldStickY = sy;
	in.digitalX = ((held & KEY_DRIGHT) ? 1 : 0) - ((held & KEY_DLEFT) ? 1 : 0);
	in.digitalY = ((held & KEY_DUP) ? 1 : 0) - ((held & KEY_DDOWN) ? 1 : 0);
	in.digitalPressedX = ((down & KEY_DRIGHT) ? 1 : 0) - ((down & KEY_DLEFT) ? 1 : 0);
	in.digitalPressedY = ((down & KEY_DUP) ? 1 : 0) - ((down & KEY_DDOWN) ? 1 : 0);
	static const struct { u32 key; uint8_t button; } kButtons[] = {
		{ BUTTON_JUMP, PLAYER_BUTTON_JUMP }, { BUTTON_ATTACK, PLAYER_BUTTON_ATTACK }, { BUTTON_BACKFLIP, PLAYER_BUTTON_BACKFLIP },
		{ BUTTON_SPECIAL, PLAYER_BUTTON_SPECIAL }, { BUTTON_TAUNT, PLAYER_BUTTON_TAUNT },
	};
	for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]); i++) {
		if (held & kButtons[i].key)
			in.held |= kButtons[i].button;
		if (down & kButtons[i].key)
			in.pressed |= kButtons[i].button;
	}
	return in;
}

static PlayerInput coopMapInput(TmnxPadSample pad, float sx, float sy, float* oldX, float* oldY)
{
	PlayerInput in = inputFrom(pad.held, pad.down, sx, sy, oldX, oldY);
	/* Pinned nxdk maps the original Xbox White button to left shoulder. */
	if (pad.held & KEY_ZL) in.held |= PLAYER_BUTTON_CHEER_UP;
	if (pad.down & KEY_ZL) in.pressed |= PLAYER_BUTTON_CHEER_UP;
	return in;
}
