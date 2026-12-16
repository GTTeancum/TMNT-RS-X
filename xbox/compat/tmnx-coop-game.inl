/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Xbox local party glue for the shared game.c. No new game loop, actors,
 * physics, enemy behavior, combat actions, level scripts, or art. */

#define COOP_RESERVE_BYTES (8u * 1024u * 1024u)
#include <tmnx-coop-scene.inl>
#include <stddef.h>

/* Scene object allocation must honor the original Character/Player layout. */
_Static_assert(offsetof(Player, c) == 0, "Player must begin with its Character");
_Static_assert(_Alignof(Player) % _Alignof(Character) == 0 &&
               sizeof(Player) % _Alignof(Player) == 0, "Player array alignment");
#ifdef __3DS__
_Static_assert(32 % _Alignof(Player) == 0, "sceneObjectsAlloc must align Player");
#else
_Static_assert(_Alignof(max_align_t) % _Alignof(Player) == 0, "calloc must align Player");
#endif

static struct {
	TmnxLocalParty party;
	Player* extra; /* Allocate only occupied slots. P1 remains the original gPlayer. */
	int character[TMNX_LOCAL_SEATS];
	Hud* hud[TMNX_LOCAL_SEATS];
	PlayerInput frameInput[TMNX_LOCAL_SEATS]; /* playerSetInput borrows, not copies. */
	float stickX[TMNX_LOCAL_SEATS], stickY[TMNX_LOCAL_SEATS];
	u32 suppress[TMNX_LOCAL_SEATS], down[TMNX_LOCAL_SEATS];
	int score[TMNX_LOCAL_SEATS], lives[TMNX_LOCAL_SEATS];
	unsigned inScene, pauseOwner;
	bool carry;
} gCoop;

static bool coopActive(void) { return gCoop.party.count > 1; }
static Player* coopPlayer(unsigned id) { return id ? &gCoop.extra[id - 1] : &gPlayer; }
static int coopId(const Player* p)
{
	for (unsigned i = 0; i < gCoop.party.count; i++)
		if (coopPlayer(i) == p) return (int)i;
	return -1;
}

static int coopPalette(const Player* p)
{
	const int id = coopId(p);
	return id > 0 ? gCoop.party.member[id].palette : gPlayerPalette;
}

static SaveHero* coopStoryHero(const Player* p)
{
	return coopId(p) > 0 && p->chr ? saveHero(saveGet(), p->chr->name) : gStoryHero;
}

static bool coopReserve(size_t need)
{
#ifdef TMNX_XBOX
	const size_t freeBytes = linearSpaceFree();
	return freeBytes >= COOP_RESERVE_BYTES && need <= freeBytes - COOP_RESERVE_BYTES;
#else
	(void)need;
	return true;
#endif
}

static void coopDispose(void)
{
	for (unsigned id = 1; id < TMNX_LOCAL_SEATS; id++)
		hudDestroy(gCoop.hud[id]);
	free(gCoop.extra);
	memset(&gCoop, 0, sizeof(gCoop));
}

static bool coopSetup(const TmnxLocalParty* party, const Characters* chars, int p1, Hud* hud, const HudEnv* env)
{
	if (!party || party->count <= 1) return true;
	if (party->count > SCENE_MAX_PLAYERS || party->count > TMNX_LOCAL_SEATS || !hud || party->member[0].seat != 0)
		return false;
	const size_t extraCount = party->count - 1;
	if (extraCount > SIZE_MAX / sizeof(Player) || !coopReserve(extraCount * sizeof(Player))) return false;
	TmnxLocalParty checked = {0};
	for (unsigned id = 0; id < party->count; id++) {
		const TmnxLocalMember* m = &party->member[id];
		if (!memchr(m->animProject, '\0', sizeof(m->animProject)) ||
		    !tmnxPartyAppend(&checked, m->seat, m->animProject, m->palette > 0 ? m->palette : DEFAULT_PALETTE)) return false;
		int which = -1;
		char folder[40];
		snprintf(folder, sizeof(folder), "/%s/", m->animProject);
		for (unsigned i = 0; i < chars->hdr->count; i++)
			if (strstr(chars->chars[i].animSet, folder)) { which = (int)i; break; }
		if (which < 0 || (!id && which != p1)) return false;
		gCoop.character[id] = which;
	}
	/* The original scene allocator zeros every actor and pairs with free. */
	gCoop.extra = sceneObjectsAlloc(extraCount, sizeof(*gCoop.extra));
	if (!gCoop.extra) return false;
	gCoop.hud[0] = hud;
	for (unsigned id = 1; id < checked.count; id++)
		if (!(gCoop.hud[id] = hudCreate(env))) { coopDispose(); return false; }
	gCoop.party = checked;
	return true;
}

static void coopBindScene(Scene* s, const Characters* chars)
{
	s->sessionCharacterCount = (int)gCoop.party.count;
	s->localPlayerCount = gCoop.party.count;
	for (unsigned id = 0; id < gCoop.party.count; id++) {
		s->localPlayers[id] = coopPlayer(id);
		s->sessionCharacters[id] = chars->chars[gCoop.character[id]].name;
	}
}

/* playerInit adds the actor immediately; detach before waiting for an
 * authored spawn. On transfers, unlink before reusing the same Player. */
static void coopDetach(Scene* scene, Player* p)
{
	if (!scene->started && scene->levelCount > 0 && scene->level[scene->levelCount - 1] == &p->c.obj)
		scene->level[--scene->levelCount] = NULL;
	sceneUnlinkAll(scene, &p->c.obj);
	sceneRemovePlayer(scene, p);
	sceneRemoveObject(scene, &p->c.obj);
}

static bool coopSpawn(Scene* scene, int id, Vec3 pos, bool forced)
{
	if (id < 0 || (unsigned)id >= gCoop.party.count || scene->localPlayerCount != gCoop.party.count ||
	    (gCoop.inScene & (1u << id)) || scene->objectCount >= SCENE_MAX_OBJECTS ||
	    scene->playerCount >= SCENE_MAX_PLAYERS) return false;
	Player* const p = coopPlayer((unsigned)id);
	if (p->c.scene != scene || p->lifeCount <= 0) return false;
	p->c.obj.active = true;
	sceneAdd(scene, &p->c.obj);
	playerLinkMessages(p);
	playerSpawn(p, pos.x, pos.y, pos.z, forced);
	if (!gCoop.inScene && scene->camera)
		cameraAddTarget(scene->camera, p->c.obj.pos.x, p->c.obj.pos.y, p->c.floorHeight);
	gCoop.inScene |= 1u << id;
	if (id == 0) gPlayerIn = true;
	return true;
}

static bool coopLoadVoice(const char* path)
{
	const char* p = strstr(path, "Players/");
	if (!p) return false;
	char folder[64], rel[96], full[256];
	p += 8;
	snprintf(folder, sizeof(folder), "%.*s", (int)strcspn(p, "/"), p);
	if (audioBankLoaded(folder)) return true;
	snprintf(rel, sizeof(rel), "sound/%s.bnk", folder);
	dataPath(rel, full, sizeof(full));
	FILE* f = fopen(full, "rb");
	if (!f) return false;
	const long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
	fclose(f);
	return n > 8 && coopReserve((size_t)n) && audioLoadBank(folder);
}

static bool coopInitActor(unsigned id, Scene* scene, const Characters* chars, const AttackList* attacks,
                          const PlayerCarry* carry, bool atLevelStart)
{
	const TchrCharacter* c = &chars->chars[gCoop.character[id]];
	Player* const p = coopPlayer(id);
	const AnimSet* set = dataSet(c->animSet);
	if (!set || !coopReserve(0) || scene->objectCount >= SCENE_MAX_OBJECTS) return false;
	playerInit(p, c, &chars->hdr->settings, set, attacks, scene, NULL, NULL);
	const LvlPlayerClass* cls = levelPlayerClass(&gLevel, c->name);
	if (cls) playerSetClass(p, cls);
	if (carry) {
		playerApplyCarry(p, carry);
	} else if (gStory) {
		const SaveHero* h = saveHero(saveGet(), c->name);
		playerSetStoryProgress(p, h ? h->powerLevel : 0, h ? h->score : 0);
	} else if (gCoop.carry) {
		p->score = gCoop.score[id];
		p->lifeCount = gCoop.lives[id];
	}
	coopDetach(scene, p);
	if (atLevelStart) preloadPlayer(&gLevel, scene, p, set, true);
	return coopReserve(0);
}

static void coopArchiveArcade(int continueLives)
{
	for (unsigned id = 1; id < gCoop.party.count; id++) {
		const Player* p = coopPlayer(id);
		gCoop.score[id] = p->score;
		gCoop.lives[id] = continueLives >= 0 ? continueLives : p->lifeCount;
	}
	gCoop.carry = coopActive();
}

static void coopKeepHeroes(void)
{
	for (unsigned id = 1; id < gCoop.party.count; id++) {
		const Player* p = coopPlayer(id);
		SaveHero* h = p->chr ? saveHero(saveGet(), p->chr->name) : NULL;
		if (h) { h->score = p->score; h->powerLevel = p->powerLevel; }
	}
}

static bool coopWiped(const Player* solo)
{
	if (!coopActive())
		return gPlayerIn && (solo->c.state == PLAYER_STATE_KO || solo->c.state == PLAYER_STATE_KO_BNO) && solo->lifeCount <= 0;
	return coopSceneWiped(solo->c.scene);
}

static void coopNeutralAfterPause(void)
{
	for (unsigned i = 0; i < gCoop.party.count; i++) {
		const TmnxPadSample pad = tmnxPadRead(gCoop.party.member[i].seat);
		gCoop.suppress[i] = pad.held;
		gCoop.stickX[i] = gCoop.stickY[i] = 0;
	}
}

static TmnxPadSample coopSample(unsigned id, u32 held, u32 down)
{
	TmnxPadSample pad = tmnxPadRead(gCoop.party.member[id].seat);
	if (id == 0) { pad.held = held; pad.down = down; }
	pad = tmnxPadAfterPause(pad, &gCoop.suppress[id]);
	gCoop.down[id] = pad.down;
	return pad;
}

static void coopInputs(Player* lead, const PlayerInput* solo, u32 held, u32 down, float sx, float sy)
{
	if (!coopActive()) { playerSetInput(lead, solo); return; }
	for (unsigned id = 0; id < gCoop.party.count; id++) {
		TmnxPadSample pad = coopSample(id, held, down);
		float x = sx, y = sy;
		if (id) readStickPosition((circlePosition){ pad.dx, pad.dy }, &x, &y);
		Player* p = coopPlayer(id);
		gCoop.frameInput[id] = coopMapInput(pad, x, y, &gCoop.stickX[id], &gCoop.stickY[id]);
		playerSetInput(p, &gCoop.frameInput[id]);
	}
}

static void coopView(ScreenView* v, const Scene* scene, const StageCamera* cam, const Stage* st,
                     const Player* solo, bool snap)
{
	if (!coopActive()) { viewUpdate(v, cam, st, solo, snap); return; }
	const float centerX = cam->x + (CAMERA_FRAME_W - 400) * 0.5f;
	const float centerY = cam->y + (CAMERA_FRAME_H - 240) * 0.5f;
	float loX = cam->x, hiX = cam->x + CAMERA_FRAME_W - 400;
	float loY = cam->y, hiY = cam->y + CAMERA_FRAME_H - 240;
	for (int i = 0; i < scene->playerCount; i++) {
		const Player* p = scene->players[i];
		if (!p->c.obj.active || !playerShouldCameraTarget(p)) continue;
		const Vec3 q = p->c.obj.pos;
		loX = fmaxf(loX, q.x + VIEW_SIDE_ROOM - 400); hiX = fminf(hiX, q.x - VIEW_SIDE_ROOM);
		loY = fmaxf(loY, q.y - shadowFloorHeight(&p->c) + VIEW_FEET_ROOM - 240);
		hiY = fminf(hiY, q.y - q.z - VIEW_HEAD_ROOM);
	}
	/* If everybody fits, keep the 3DS crop centered within that interval.
	 * Otherwise share the crop evenly, never move the authored camera. */
	const float x = loX <= hiX ? fminf(fmaxf(centerX, loX), hiX) : (loX + hiX) * 0.5f;
	const float y = loY <= hiY ? fminf(fmaxf(centerY, loY), hiY) : (loY + hiY) * 0.5f;
	const float blend = snap ? 1.0f : 1.0f - expf(-VIEW_FOLLOW * FRAME_TIME);
	v->slideX += (fminf(fmaxf(x, cam->x), cam->x + CAMERA_FRAME_W - 400) - cam->x - v->slideX) * blend;
	v->slideY += (fminf(fmaxf(y, cam->y), cam->y + CAMERA_FRAME_H - 240) - cam->y - v->slideY) * blend;
	v->x = roundf(fminf(fmaxf(cam->x + v->slideX, 0), fmaxf(st->hdr->playfieldW - 400.0f, 0)));
	v->y = roundf(fminf(fmaxf(cam->y + v->slideY, 0), fmaxf(st->hdr->playfieldH - 240.0f, 0)));
}

static void coopHudStart(void)
{
	for (unsigned id = 0; id < gCoop.party.count; id++) {
		if (id) hudPanelStart(gCoop.hud[id], coopPlayer(id));
		hudSetLocalPlayer(gCoop.hud[id], id + 1);
	}
}

static const float kCoopHudXY[TMNX_LOCAL_SEATS][2] = { {0,0}, {250,0}, {0,165}, {250,165} };

static void coopHudTick(void)
{
	if (coopActive()) hudPartyOverlayTick(gCoop.hud[0], &gPlayer, FRAME_TIME);
	for (unsigned id = 1; id < gCoop.party.count; id++) {
		Hud* const h = gCoop.hud[id];
		const u32 keys = gCoop.down[id];
		hudButtonsPressed(h, !!(keys & KEY_A), !!(keys & KEY_X), !!(keys & KEY_L));
		hudPanelTick(h, coopPlayer(id), kCoopHudXY[id][0], kCoopHudXY[id][1], FRAME_TIME);
	}
}

static void coopHudDraw(void)
{
	for (unsigned id = 0; id < gCoop.party.count; id++) {
		if (id) hudPanelDraw(gCoop.hud[id], 0, 0);
		if (!tmnxPadRead(gCoop.party.member[id].seat).attached) {
			const GameFont* const f = fontNamed("AverageJoe");
			if (f) menuDrawTextAligned(f, "RECONNECT", kCoopHudXY[id][0] + 66, kCoopHudXY[id][1] + 58,
			                           1, 0.8f, C2D_Color32(255, 224, 96, 255), C2D_Color32(0, 0, 0, 255));
		}
	}
}
