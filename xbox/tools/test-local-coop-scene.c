/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Headless integration of the original engine with user-prepared E1 data.
 * No bespoke enemy AI, gameplay loop, stages, assets, or hardware timings. */
#include <3ds.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "player.h"
#include "camblock.h"
#include "cutscene.h"
#include "settings.h"
#include "stage_format.h"
#include "lz11.h"
#include "tmnx-local-party.h"
#include "tmnx-coop-input.inl"
#ifndef COOP_SOLO_BASELINE
#include "tmnx-coop-scene.inl"
#endif

typedef struct {
	CollisionMap collision;
	const float* path;
	int pathCount;
	float cameraX, cameraY;
	uint8_t* stage;
	uint8_t* level;
	const LvlHeader* lh;
	const LvlObject* objects;
	const TchrHeader* ch;
	AttackList attacks;
	const char* root;
	void* chars;
	void* atk;
	void* anm[4];
	AnimSet set[4];
	const TchrCharacter* heroes[4];
} Data;

typedef struct {
	const Data* d;
	Player pl[4];
	PlayerInput input[4];
	Vec3 spawnPos[4];
	float oldX[4], oldY[4];
	TmnxPadBank pads;
	TmnxLocalParty party;
	unsigned count, seen, spawns;
	bool story;
} Team;

static void* readFile(const char* path, size_t* n)
{
	FILE* f = fopen(path, "rb");
	if (!f) { perror(path); exit(2); }
	assert(fseek(f, 0, SEEK_END) == 0);
	long len = ftell(f);
	assert(len > 0 && fseek(f, 0, SEEK_SET) == 0);
	*n = (size_t)len;
	void* raw = malloc(*n);
	assert(raw && fread(raw, 1, *n, f) == *n);
	fclose(f);
	return raw;
}

static Data* loadData(const char* dir, const char* levelFile, const char* stageFile)
{
	Data* d = calloc(1, sizeof(*d)); assert(d);
	d->root = dir;
	char path[1024];
	size_t n;
	snprintf(path, sizeof(path), "%s/%s", dir, levelFile);
	d->level = readFile(path, &n);
	size_t header, length = lz11Size(d->level, n, &header);
	if (length) {
		uint8_t* decoded = malloc(length);
		assert(decoded && lz11Decode(d->level + header, n - header, decoded, length));
		free(d->level);
		d->level = decoded;
	}
	d->lh = (const LvlHeader*)d->level;
	assert(d->lh->magic == LVL_MAGIC && d->lh->version == LVL_VERSION);
	d->objects = (const LvlObject*)(d->level + d->lh->objectsOffset);
	snprintf(path, sizeof(path), "%s/%s", dir, stageFile);
	d->stage = readFile(path, &n);
	const TstgHeader* h = (const TstgHeader*)d->stage;
	assert(h->magic == TSTG_MAGIC && h->version == TSTG_VERSION);
	const uint8_t* p = d->stage + sizeof(*h) + tstgSheetTables(h) +
	                   h->priorityCount * sizeof(TstgPriority) + h->animSetCount * 4;
	p += h->imageCount * sizeof(TstgImage) + h->pieceCount * sizeof(TanmPiece);
	p += h->spriteCount * sizeof(TstgSprite) + h->animCount * sizeof(TstgAnim);
	const TstgObject* st = (const TstgObject*)p;
	p += h->objectCount * sizeof(TstgObject);
	p = physicsReadMap(&d->collision, h->hmWidth, h->hmHeight, h->hmTileSize, p);
	d->path = (const float*)p; d->pathCount = (int)h->pathCount;
	const char* strings = (const char*)(p + h->pathCount * 8u);
	for (unsigned i = 0; i < h->objectCount; i++) if (!strcmp(strings + st[i].type, "BeatEmUpCamera")) {
		d->cameraX = st[i].x; d->cameraY = st[i].y; break;
	}
	snprintf(path, sizeof(path), "%s/attacks.bin", dir);
	d->atk = readFile(path, &n);
	d->attacks = (AttackList){ (const AttackStats*)((const uint8_t*)d->atk + 12), (int)((uint32_t*)d->atk)[2] };
	snprintf(path, sizeof(path), "%s/characters.bin", dir);
	d->chars = readFile(path, &n); d->ch = d->chars;
	assert(d->ch->magic == TCHR_MAGIC && d->ch->version == TCHR_VERSION);
	const char* heroes[4] = { "Leonardo", "Donatello", "Michelangelo", "Raphael" };
	for (unsigned i = 0; i < 4; i++) {
		char key[32]; snprintf(key, sizeof(key), "/%s/", heroes[i]);
		const TchrCharacter* c = (const TchrCharacter*)(d->ch + 1);
		for (int k = 0; k < d->ch->count; k++) if (strstr(c[k].animSet, key)) d->heroes[i] = c + k;
		assert(d->heroes[i]);
		snprintf(path, sizeof(path), "%s/%s", dir, d->heroes[i]->animSet);
		d->anm[i] = readFile(path, &n);
		assert(animDataParse(&d->set[i], d->anm[i], n));
	}
	return d;
}

static void setClass(Player* p, const Data* d, unsigned i)
{
	const LvlPlayerClass* cls = (const LvlPlayerClass*)(d->level + d->lh->playerClassesOffset);
	for (uint32_t k = 0; k < d->lh->playerClassCount; k++) if (!strcmp(cls[k].name, d->heroes[i]->name)) {
		playerSetClass(p, cls + k);
		return;
	}
	assert(!"expected an authored player class");
}

static bool addPlayer(Scene* s, int id, Vec3 pos, bool force, void* ctx)
{
	Team* t = ctx;
	if (id < 0 || (unsigned)id >= t->count || (t->seen & (1u << id))) return false;
	Player* p = &t->pl[id];
	playerInit(p, t->d->heroes[id], &t->d->ch->settings, &t->d->set[id], &t->d->attacks, s, NULL, NULL);
	setClass(p, t->d, (unsigned)id);
	if (s->story) playerSetStoryProgress(p, 0, 0);
	playerLinkMessages(p);
	playerSpawn(p, pos.x, pos.y, pos.z, force);
	t->spawnPos[id] = pos;
	t->seen |= 1u << id; ++t->spawns;
	return true;
}

static void setup(Scene* s, StageCamera* camera, Team* t, const Data* d, unsigned n, bool story)
{
	memset(t, 0, sizeof(*t)); t->d = d; t->count = n; t->story = story;
	gSettings = *(const LvlSettings*)(d->level + d->lh->settingsOffset);
	flashBuildSettingsAnims();
	cameraInit(camera, d->path, d->pathCount, (float)(d->collision.width * d->collision.tileSize),
	           (float)(d->collision.height * d->collision.tileSize), d->cameraX, d->cameraY);
	sceneInit(s, camera, &d->collision, &d->attacks);
	s->story = story;
	s->spawnPlayer = addPlayer; s->spawnPlayerCtx = t;
	for (uint32_t i = 0; i < d->lh->objectCount; i++) {
		const LvlObject* o = &d->objects[i];
		if (o->kind == LVL_OBJ_PLAYER_SPAWN)
			sceneAddSpawnPoint(s, o->data, (Vec3){ o->pos[0], o->pos[1], o->pos[2] });
	}
	assert(s->spawnPointCount > 0);
#ifndef COOP_SOLO_BASELINE
	if (n > 1) {
		s->localPlayerCount = n;
		s->sessionCharacterCount = (int)n;
		for (unsigned i = 0; i < n; i++) {
			s->localPlayers[i] = &t->pl[i];
			s->sessionCharacters[i] = d->heroes[i]->name;
		}
	}
#endif
	for (unsigned i = 0; i < n; i++) {
		assert(tmnxPartyAppend(&t->party, i, d->heroes[i]->name, 1));
		assert(tmnxPadSeatFor(&t->pads, 100 + (int)i, i + 1) == (int)i);
		tmnxPadAttach(&t->pads, i, 100 + (int)i, i + 1);
		tmnxPadUpdate(&t->pads, i, 0, 0, 0);
	}
	sceneReset(s);
	assert(s->playerCount == (int)n && t->spawns == n);
	sceneSpawnPlayers(s, true);
	assert(s->playerCount == (int)n && t->spawns == n);
	cameraStart(camera, t->pl[0].c.obj.pos.x, t->pl[0].c.obj.pos.y, t->pl[0].c.floorHeight);
}

static const float dt = 1.0f / 60.0f;
static void feed(Scene* s, Team* t, const u32 keys[4])
{
	for (unsigned i = 0; i < t->count; i++) {
		tmnxPadUpdate(&t->pads, i, keys[i], 0, 0);
		const TmnxPadSample pad = t->pads.seat[t->party.member[i].seat].input;
		t->input[i] = t->count > 1 ? coopMapInput(pad, 0, 0, &t->oldX[i], &t->oldY[i])
		                            : inputFrom(pad.held, pad.down, 0, 0, &t->oldX[i], &t->oldY[i]);
		playerSetInput(&t->pl[i], &t->input[i]);
	}
	sceneTick(s, dt);
}

static void solo(const Data* d, bool story)
{
	Scene* s = calloc(1, sizeof(*s)); Team* t = calloc(1, sizeof(*t)); StageCamera camera;
	assert(s && t);
	srand(401);
	setup(s, &camera, t, d, 1, story);
	for (unsigned k = 0; k < 110; k++) {
		const u32 keys[4] = { (k >= 12 && k < 28 ? KEY_DRIGHT : 0) | (k == 37 ? KEY_Y : 0) |
		                     (k == 68 ? KEY_B : 0) | (k > 80 && k < 93 ? KEY_DDOWN : 0) };
		feed(s, t, keys);
		const Player* p = &t->pl[0];
		if (playerShouldCameraTarget(p)) cameraUpdate(&camera, p->c.obj.pos.x, p->c.obj.pos.y, p->c.floorHeight, dt);
		printf("%u %d %u %a %a %a %a %a %d %d %u\n", k, story, p->c.state, (double)p->c.obj.pos.x,
		       (double)p->c.obj.pos.y, (double)p->c.obj.pos.z, (double)camera.x, (double)camera.y,
		       p->lifeCount, p->c.hp, p->c.anim.frame);
	}
	sceneFree(s); free(s); free(t);
}

#ifndef COOP_SOLO_BASELINE
static void gamepadLifecycle(Scene* s, Team* t)
{
	const u32 none[4] = {0};
	for (unsigned k = 0; k < 60; k++) feed(s, t, none);
	const u32 keys[4] = { KEY_DRIGHT, KEY_DLEFT | KEY_Y, KEY_DUP | KEY_B, KEY_DDOWN | KEY_A };
	feed(s, t, keys);
	assert(t->pl[0].in->digitalX == 1 && !(t->pl[0].in->held & PLAYER_BUTTON_ATTACK));
	assert(t->pl[1].in->digitalX == -1 && (t->pl[1].in->held & PLAYER_BUTTON_ATTACK));
	assert(t->pl[2].in->digitalY == 1 && (t->pl[2].in->held & PLAYER_BUTTON_JUMP));
	assert(t->pl[3].in->digitalY == -1 && (t->pl[3].in->held & PLAYER_BUTTON_BACKFLIP));
	for (unsigned i = 0; i < 4; i++) assert(scenePlayerById(s, (int)i) == &t->pl[i]);
	tmnxPadDetach(&t->pads, 1);
	feed(s, t, keys);
	assert(!t->pl[1].in->held && !t->pl[1].in->pressed && t->pl[1].in->digitalX == 0);
	assert(t->pl[2].in->held == PLAYER_BUTTON_JUMP && t->pl[3].in->held == PLAYER_BUTTON_BACKFLIP);
	assert(tmnxPadSeatFor(&t->pads, 451, 2) == 1);
	tmnxPadAttach(&t->pads, 1, 451, 2);
	feed(s, t, keys); /* a held attack survives physically but does not enter the game */
	assert(!t->pl[1].in->held && !t->pl[1].in->pressed && t->pl[1].in->digitalX == 0);
	feed(s, t, none);
	feed(s, t, keys);
	assert(t->pl[1].in->pressed & PLAYER_BUTTON_ATTACK);
	for (unsigned i = 0; i < 4; i++) assert(scenePlayerById(s, (int)i) == &t->pl[i]);
	float x, y;
	assert(coopCameraTarget(s, &x, &y));
	assert(isfinite(x) && isfinite(y));
	printf("independent four real Players; disconnect holds P2's slot while P3/P4 continue; replug requires neutral\n");
}

static void reviveAtAuthoredSpawn(Scene* s, Team* t)
{
	for (unsigned i = 0; i < t->count; i++) {
		Vec3 pos = s->spawnPoints[0];
		pos.x += (float)(i * 8);
		pos.z = (float)physicsHeightAt(s->map, pos.x, pos.y, NULL);
		t->pl[i].c.hp = t->pl[i].c.maxHP;
		playerSpawn(&t->pl[i], pos.x, pos.y, pos.z, true);
	}
	const u32 none[4] = {0};
	for (unsigned k = 0; k < 90; k++) feed(s, t, none);
	const int lives = t->pl[1].lifeCount;
	assert(lives > 0);
	charDie(&t->pl[1].c);
	unsigned count = 0;
	while (!playerIsInStateKO_BNO(&t->pl[1]) && count++ < 120) feed(s, t, none);
	assert(playerIsInStateKO_BNO(&t->pl[1]));
	assert(t->pl[1].lifeCount == lives && !coopSceneWiped(s));
	const u32 revive[4] = { KEY_ZL, 0, 0, 0 };
	for (unsigned k = 0; k < 360 && (t->pl[1].c.hp <= 0 || playerIsInStateKO(&t->pl[1])); k++)
		feed(s, t, revive);
	assert(t->pl[1].c.hp > 0 && !playerIsInStateKO(&t->pl[1]));
	assert(t->pl[1].lifeCount == lives);
	printf("White -> existing revive state -> original HP restore, no life lost\n");
}

static uint32_t authoredMask(const LvlCamBlock* data, const LvlWave* waves, int difficulty)
{
	uint32_t mask = 0;
	for (int j = 0; j < data->waveCount; j++)
		if (waves[j].availableDifficulty & difficulty) mask |= UINT32_C(1) << j;
	return mask;
}

static void authoredWaves(const Data* d, bool story)
{
	const LvlCamBlock* block = (const LvlCamBlock*)(d->level + d->lh->camBlocksOffset);
	const LvlWave* pool = (const LvlWave*)(d->level + d->lh->wavesOffset);
	const LvlWave* end = (const LvlWave*)(d->level + d->lh->endBlocksOffset);
	const LevelGroups groups = { (const LvlGroup*)(d->level + d->lh->groupsOffset),
	                            (const int32_t*)(d->level + d->lh->groupMembersOffset), (int)d->lh->groupCount };
	unsigned proofs = 0;
	for (uint32_t i = 0; i < d->lh->objectCount; i++) {
		const LvlObject* o = &d->objects[i];
		if (o->kind != LVL_OBJ_CAMBLOCK) continue;
		const LvlCamBlock* b = block + o->data;
		if (b->introWave >= 0 || b->waveCount < 2 || b->waveCount > CAMBLOCK_MAX_WAVES || b->isManagedManually) continue;
		const LvlWave* waves = pool + b->firstWave;
		const uint32_t solo = authoredMask(b, waves, 1), four = authoredMask(b, waves, 4);
		if (solo == four || !four || b->zone.w < CAMERA_FRAME_W - 48 || b->zone.h < CAMERA_FRAME_H - 48) continue;
		for (unsigned n = 1; n <= 4; n++) {
			// Real CamBlock and real wave table. This test isolates eligibility,
			// so it doesn't instantiate the level's enemies, effects or score.
			Scene* s = calloc(1, sizeof(*s)); StageCamera c = {0}; CamBlock test;
			assert(s);
			sceneInit(s, &c, &d->collision, &d->attacks);
			if (n > 1) s->localPlayerCount = n; else s->playerCount = 1;
			camBlockInit(&test, b, waves, end + b->firstEndBlock, &groups, o, s);
			c.x = o->pos[0] + (float)b->zone.x + 0.5f * (b->zone.w - CAMERA_FRAME_W);
			c.y = o->pos[1] + (float)b->zone.y + 0.5f * (b->zone.h - CAMERA_FRAME_H);
			test.obj.vt->reset(&test.obj, s);
			test.obj.vt->postReset(&test.obj, s);
			test.obj.active = true;
			camBlockTrigger(&test, s);
			const int bit = n == 1 ? 1 : n <= 3 ? 2 : 4;
			assert(test.difficulty == bit);
			uint32_t played = 0;
			for (int k = 0; k < b->waveCount + 8 && test.state != CAMBLOCK_DONE; k++) {
				// This detached fixture has no live enemies, so exhaust extra
				// time and observe the real gate's next-wave state transitions.
				test.obj.vt->tick(&test.obj, s, 60.0f);
				if (test.state == CAMBLOCK_ACTIVE && test.currentWaveIndex >= 0 &&
				    test.currentWaveIndex < b->waveCount)
					played |= UINT32_C(1) << test.currentWaveIndex;
			}
			assert(test.state == CAMBLOCK_DONE);
			assert(played == authoredMask(b, waves, bit));
			sceneFree(s); free(s);
		}
		printf("%s authored gate %s: 1P mask %08x, 2/3P %08x, 4P %08x\n",
		       story ? "Story" : "Arcade", o->name, solo, authoredMask(b, waves, 2), four);
		if (++proofs == 3) break;
	}
	assert(proofs >= 2);
}

static void authoredJoin(const Data* d, bool story)
{
	const CutsceneLibrary lib = {
		(const LvlCutscene*)(d->level + d->lh->cutscenesOffset),
		(const LvlCutsceneCast*)(d->level + d->lh->cutsceneCastsOffset),
		(const LvlCutsceneAction*)(d->level + d->lh->cutsceneActionsOffset),
		(const LvlCutsceneVO*)(d->level + d->lh->cutsceneVOsOffset)
	};
	const LvlCutscenePlayer* cp = (const LvlCutscenePlayer*)(d->level + d->lh->cutscenePlayersOffset);
	const LvlObject* take = NULL;
	const LvlCutscenePlayer* info = NULL;
	Vec3 expected[4];
	for (uint32_t o = 0; o < d->lh->objectCount && !take; o++) {
		if (d->objects[o].kind != LVL_OBJ_CUTSCENE_PLAYER || !d->objects[o].startActive) continue;
		const LvlCutscenePlayer* candidate = &cp[d->objects[o].data];
		const LvlCutscene* sc = &lib.cutscenes[candidate->cutscene];
		unsigned mask = 0;
		for (int i = 0; i < sc->actionCount; i++) {
			const LvlCutsceneAction* a = &lib.actions[sc->firstAction+i];
			if (a->kind != CS_SPAWN_PLAYER || a->cast < 0 || a->cast >= sc->castCount) continue;
			const LvlCutsceneCast* who = &lib.casts[sc->firstCast+a->cast];
			if (who->kind != CS_CAST_PLAYER || who->playerId < 0 || who->playerId >= 4) continue;
			mask |= 1u << who->playerId;
			expected[who->playerId] = (Vec3){a->pos[0], a->pos[1], a->pos[2]};
			if (a->targetCast >= 0 && a->targetCast < sc->castCount) {
				const char* name = lib.casts[sc->firstCast+a->targetCast].objectName;
				for (uint32_t k = 0; k < d->lh->objectCount; k++) if (!strcmp(name, d->objects[k].name)) {
					const float* p = d->objects[k].pos;
					expected[who->playerId] = (Vec3){p[0], p[1], p[2]};
					break;
				}
			}
		}
		if (mask == 15) { take = &d->objects[o]; info = candidate; }
	}
	assert(take && info);

	Scene* s = calloc(1, sizeof(*s)); Team* t = calloc(1, sizeof(*t)); StageCamera camera;
	assert(s && t); setup(s, &camera, t, d, 4, story);
	for (unsigned i = 0; i < 4; i++) {
		Player* p = &t->pl[i]; sceneUnlinkAll(s, &p->c.obj); sceneRemovePlayer(s, p); sceneRemoveObject(s, &p->c.obj);
	}
	t->seen = t->spawns = 0;
	s->spawnPointCount = 0; // prohibit ordinary spawn fallback, prove the authored cutscene only
	const LvlCutscene* script = &lib.cutscenes[info->cutscene];
	WaveProxy* markers = calloc((size_t)script->castCount, sizeof(*markers)); assert(markers);
	for (int i = 0; i < script->castCount; i++) {
		const LvlCutsceneCast* a = &lib.casts[script->firstCast+i];
		if (a->kind != CS_CAST_GAMEOBJECT || sceneFindByName(s, a->objectName)) continue;
		for (uint32_t k = 0; k < d->lh->objectCount; k++) if (!strcmp(a->objectName, d->objects[k].name)) {
			waveProxyInit(&markers[i], &d->objects[k], false, s);
			break;
		}
	}
	CutscenePlayer intro;
	cutscenePlayerInit(&intro, info, &lib, take, NULL, s);
	cutscenePlayerResolve(&intro);
	intro.proxy.obj.vt->reset(&intro.proxy.obj, s);
	const u32 none[4] = {0};
	for (unsigned k = 0; k < 1800 && t->seen != 15; k++) feed(s, t, none);
	assert(t->seen == 15 && t->spawns == 4 && s->playerCount == 4);
	for (int i = 0; i < 4; i++) {
		assert(scenePlayerById(s, i) == &t->pl[i]);
		assert(memcmp(&t->spawnPos[i], &expected[i], sizeof(Vec3)) == 0);
	}
	printf("%s original %s script spawned P1-P4 at exact authored entrances, no fallback\n", story ? "Story" : "Arcade", take->name);
	cutscenePlayerFree(&intro); sceneFree(s); free(s); free(t); free(markers);
}

static void teamKO(Scene* s, Team* t)
{
	const u32 none[4] = {0};
	for (unsigned k = 0; k < 90; k++) feed(s, t, none);
	for (unsigned id = 0; id < 4; id++) t->pl[id].lifeCount = 1;
	charDie(&t->pl[0].c);
	for (unsigned k = 0; k < 90; k++) feed(s, t, none);
	assert(!coopSceneWiped(s));
	for (unsigned id = 1; id < 4; id++) charDie(&t->pl[id].c);
	for (unsigned k = 0; k < 240 && !coopSceneWiped(s); k++) feed(s, t, none);
	assert(coopSceneWiped(s));
	for (unsigned id = 0; id < 4; id++) assert(t->pl[id].lifeCount == 0);
	printf("P1 down does not end party; team game-over condition waits for all four exhausted actors\n");
}

static void four(const Data* d, bool story)
{
	Scene* s = calloc(1, sizeof(*s)); Team* t = calloc(1, sizeof(*t)); StageCamera c;
	assert(s && t);
	srand(401);
	setup(s, &c, t, d, 4, story);
	gamepadLifecycle(s, t);
	reviveAtAuthoredSpawn(s, t);
	PlayerCarry carries[4]; int score[4], health[4];
	for (unsigned id = 0; id < 4; id++) {
		Player* p = &t->pl[id];
		p->score = 31 + (int)id * 17; // independent fixture values, not gameplay tuning
		score[id] = p->score; health[id] = p->c.hp;
		carries[id] = playerSaveCarry(p);
		sceneUnlinkAll(s, &p->c.obj); sceneRemovePlayer(s, p); sceneRemoveObject(s, &p->c.obj);
		assert(!scenePlayerById(s, (int)id));
	}
	assert(s->playerCount == 0);
	sceneFree(s);
	setup(s, &c, t, d, 4, story);
	for (unsigned id = 0; id < 4; id++) {
		Player* p = &t->pl[id];
		playerApplyCarry(p, carries + id);
		assert(p->score == score[id] && p->c.hp == health[id] && p->lifeCount == carries[id].lifeCount);
		assert(scenePlayerById(s, (int)id) == p);
	}
	assert(!coopSceneWiped(s));
	printf("%s room actor teardown/reinitialization preserves four independent scores, HP and lives\n", story ? "Story" : "Arcade");
	teamKO(s, t);
	sceneFree(s); free(s); free(t);
	authoredWaves(d, story);
	authoredJoin(d, story);
}
#endif

int main(int argc, char** argv)
{
	if (argc != 3 || (strcmp(argv[2], "solo") && strcmp(argv[2], "party"))) {
		fprintf(stderr, "usage: %s OWNED_DATA_DIR solo|party\n", argv[0]); return 2;
	}
	const char* stg = "stage/Stage/Stage_01/Level_01_complete.stg";
	Data* arcade = loadData(argv[1], "level/Stage_01.lvl", stg);
	Data* story = loadData(argv[1], "level/Stage_01_story.lvl", stg);
	if (!strcmp(argv[2], "solo")) {
		solo(arcade, false); solo(story, true);
	} else {
#ifndef COOP_SOLO_BASELINE
		four(arcade, false); four(story, true);
#else
		return 2;
#endif
	}
	return 0;
}
