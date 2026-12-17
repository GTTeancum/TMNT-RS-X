/* Standalone synthetic fixtures for the real frontend/anim sources. No game data or emulator. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../stage/source/frontend.c"
#include "pal.h"

static const char *const aPath = "anim/Menu/CharacterSelect/A/A.anm";
static const char *const bPath = "anim/Menu/CharacterSelect/B/B.anm";
static const char *const cPath = "anim/Menu/CharacterSelect/C/C.anm";
static const char *const sharedTex = "fixture/shared.t3x";
static const char *const otherTex = "fixture/other.t3x";
static const char *const directTex = "fixture/direct.t3x";

static struct { void* p; size_t n; } live[4096];
static size_t held, peak, peakTextures, textures;
static unsigned fileReads, sheetLoads, deletes, waits, loops, failCalloc;
static bool asyncMode, failRead, failFile, failDense, failDecode, failSheetTop;
static unsigned quitAt;
static uint8_t crystals[SAVE_SURVIVAL_DIMENSIONS];
static SaveGame testSave;
SaveGame* saveGet(void) { return &testSave; }
uint8_t* saveHeroCrystals(SaveGame* save, const char* name) {
	assert(save == &testSave && strcmp(name, "A") == 0);
	return crystals;
}
static const FeChar hero = {.internalName = "A"};
static const char* failSheet;
void* __real_malloc(size_t);
void* __real_calloc(size_t, size_t);
void __real_free(void*);
static void* track(void* p, size_t n) {
	if (!p) return NULL;
	for (size_t i = 0; i < sizeof(live) / sizeof(*live); i++) {
		if (!live[i].p) {
			live[i].p = p;
			live[i].n = n;
			held += n;
			if (held > peak) peak = held;
			return p;
		}
	}
	abort();
}
void* __wrap_malloc(size_t size) {
	if (failSheetTop && size == 2) { failSheetTop = false; return NULL; }
	return track(__real_malloc(size), size);
}
void* __wrap_calloc(size_t count, size_t size) {
	if (failCalloc && --failCalloc == 0) return NULL;
	return track(__real_calloc(count, size), count * size);
}
void __wrap_free(void* p) {
	if (!p) return;
	for (size_t i = 0; i < sizeof(live) / sizeof(*live); i++) {
		if (live[i].p == p) {
			held -= live[i].n;
			live[i].p = NULL;
			__real_free(p);
			return;
		}
	}
	abort(); /* invalid/double free or owner freed through a borrower */
}

static void emit(uint8_t** at, const void* value, size_t n) {
	memcpy(*at, value, n);
	*at += n;
}

void* dataReadFile(const char* path, size_t* size) {
	fileReads++;
	*size = 0;
	if (failRead) { failRead = false; return NULL; }
	bool a = strcmp(path, aPath) == 0, b = strcmp(path, bPath) == 0, c = strcmp(path, cPath) == 0;
	if (!a && !b && !c) return NULL;
	const char* indexName = c ? otherTex : sharedTex; /* A and B have the same sheet paths but distinct palettes */
	char strings[128] = {0};
	size_t directOff = strlen(indexName) + 1, animOff = directOff + strlen(directTex) + 1;
	strcpy(strings, indexName);
	strcpy(strings + directOff, directTex);
	strcpy(strings + animOff, "Idle");
	const TanmHeader hdr = {.magic = failFile ? 0 : TANM_MAGIC, .version = TANM_VERSION, .sheetCount = 2,
		.paletteRows = 4, .paletteGroups = 1, .variantCount = 1, .animCount = 1,
		.frameCount = 2, .pieceCount = 4, .boxCount = 1, .stringBytes = (uint32_t)(animOff + 5)};
	failFile = false;
	const uint32_t names[] = {0, (uint32_t)directOff};
	uint8_t palettes[4][256][4] = {0};
	for (unsigned row = 0; row < 4; row++) {
		for (unsigned i = 1; i < 256; i++) {
			palettes[row][i][0] = (uint8_t)(i + row * 37 + (b ? 13 : 0));
			palettes[row][i][1] = (uint8_t)(i ^ (row * 51));
			palettes[row][i][2] = (uint8_t)(i + row + 8);
			palettes[row][i][3] = (uint8_t)(1 + i * 7 + row * 21);
		}
	}
	const uint8_t groups[] = {0, TANM_DIRECT, 0, 0};
	const TanmFrameImage imgs[] = {{.pieceFirst = 0, .pieceCount = 2}, {.pieceFirst = 2, .pieceCount = 2}};
	const TanmAnim anim = {.name = (uint32_t)animOff, .frameCount = 2, .flags = TANM_ANIM_CYCLE_ON_LAST_FRAME};
	const TanmFrame fr[] = {
		{.duration = 0.05f, .attackCount = 1, .rectW = 12, .rectH = 8},
		{.duration = 0.10f, .rectW = 12, .rectH = 8},
	};
	const TanmPiece pieces[] = {
		{.sheet = 0, .w = 4, .h = 4}, {.sheet = 1, .w = 4, .h = 4, .offX = 5},
		{.sheet = 0, .x = 3, .y = 1, .w = 4, .h = 4, .offX = 2},
		{.sheet = 1, .x = 1, .y = 2, .w = 3, .h = 2, .offX = 7},
	};
	const TanmBox box = {.name = (uint32_t)(animOff + 4), .w = 4, .h = 4};
	size_t n = sizeof(hdr) + sizeof(names) + sizeof(palettes) + sizeof(groups) + sizeof(imgs) + sizeof(anim)
		+ sizeof(fr) + sizeof(pieces) + sizeof(box) + hdr.stringBytes;
	uint8_t* out = malloc(n), *at = out;
	if (!out) return NULL;
	emit(&at, &hdr, sizeof(hdr));
	emit(&at, names, sizeof(names));
	emit(&at, palettes, sizeof(palettes));
	emit(&at, groups, sizeof(groups));
	emit(&at, imgs, sizeof(imgs));
	emit(&at, &anim, sizeof(anim));
	emit(&at, fr, sizeof(fr));
	emit(&at, pieces, sizeof(pieces));
	emit(&at, &box, sizeof(box));
	emit(&at, strings, hdr.stringBytes);
	assert((size_t)(at - out) == n);
	*size = n;
	return out;
}

static struct { C3D_Tex* tex; uint8_t* top; bool fail; } jobs[256];
static unsigned queued;
static void destroyTex(C3D_Tex* tex) {
	if (!tex->data) return;
	/* Assert the retirement order, not just the absence of a double free. */
	for (int i = 0; i < MAX_SETS; i++) {
		FeSet* own = &gSets[i];
		if (!own->ok || own->sheetOwner || !own->view.sheets)
			continue;
		for (int j = 0; j < own->data.hdr->sheetCount; j++) {
			if (&((C3D_Tex*)own->view.sheets)[j] != tex)
				continue;
			assert(own->sheetViews == 0);
			for (int k = 0; k < MAX_SETS; k++)
				assert(gSets[k].sheetOwner != own);
		}
	}
	textures -= tex->size;
	deletes++;
	free(tex->data);
	memset(tex, 0, sizeof(*tex));
}
void dataDecodeFinish(void) {
	waits++;
	for (unsigned i = 0; i < queued; i++) {
		if (jobs[i].fail)
			destroyTex(jobs[i].tex);
		else if (jobs[i].top)
			*jobs[i].top = 31;
	}
	queued = 0;
}
void C3D_TexDelete(C3D_Tex* tex) {
	if (queued) dataDecodeFinish();
	destroyTex(tex);
}
bool dataLoadTextureTop(const char* rel, C3D_Tex* t, uint8_t* top) {
	bool direct = strcmp(rel, directTex) == 0, other = strcmp(rel, otherTex) == 0;
	assert(direct || other || strcmp(rel, sharedTex) == 0);
	sheetLoads++;
	bool fault = failSheet && strcmp(failSheet, rel) == 0;
	if (fault && failDense) { failDense = false; return false; }
	t->width = direct ? 8 : 128;
	t->height = direct ? 8 : 256;
	t->fmt = direct ? GPU_RGBA8 : GPU_L8;
	t->size = (uint32_t)t->width * t->height * (direct ? 4 : 1);
	uint8_t* bytes = t->data = malloc(t->size);
	assert(bytes);
	for (unsigned i = 0; i < t->size; i++)
		bytes[i] = direct ? (uint8_t)(i * 17) : (uint8_t)((i + i / 128 * 3 + (other ? 11 : 0)) % 32);
	textures += t->size;
	if (textures > peakTextures) peakTextures = textures;
	if (asyncMode) {
		assert(queued < sizeof(jobs) / sizeof(*jobs));
		jobs[queued++] = (typeof(jobs[0])){t, top, fault && failDecode};
		if (fault) failDecode = false;
	} else if (top) {
		*top = 31;
	}
	return true;
}

bool aptMainLoop(void) { return ++loops != quitAt; }
void playlogLateLoad(const char* sheet) { (void)sheet; }
void palForget(const uint8_t* palette) { (void)palette; }
void C2D_SetTintMode(int mode) { (void)mode; }
C3D_TexEnv* C3D_GetTexEnv(int stage) { (void)stage; abort(); }
void C3D_TexEnvFunc(C3D_TexEnv* e, int mode, int fn) { (void)e; (void)mode; (void)fn; abort(); }

static const uint8_t* pal;
static const C3D_Tex* palTex;
static int palColors;
void palBegin(const uint8_t* p, int n, const C3D_Tex* t) {
	assert(!pal && p && n == 32 && t->fmt == GPU_L8);
	pal = p; palTex = t; palColors = n;
}
void palDone(void) { pal = NULL; palTex = NULL; palColors = 0; }

typedef struct {
	unsigned count;
	struct { float x, y, z; uint16_t w, h; uint8_t rgba[64]; } quads[4];
} Proof;
static Proof proof;
bool C2D_DrawImageAt(C2D_Image image, float x, float y, float depth, const C2D_ImageTint* tint, float sx, float sy) {
	assert(!tint && sx == 1 && sy == 1 && image.tex->data && proof.count < 4);
	const Tex3DS_SubTexture* sub = image.subtex;
	typeof(proof.quads[0])* q = &proof.quads[proof.count++];
	q->x = x; q->y = y; q->z = depth; q->w = sub->width; q->h = sub->height;
	assert(q->w * q->h <= 16);
	const uint8_t* t = image.tex->data;
	for (unsigned i = 0; i < q->h; i++) {
		unsigned v = (unsigned)((1 - sub->top) * image.tex->height) + i;
		for (unsigned j = 0; j < q->w; j++) {
			bool flip = sub->left > sub->right;
			unsigned u = (unsigned)(sub->left * image.tex->width) + (flip ? -1 - (int)j : (int)j);
			unsigned p = v * image.tex->width + u;
			const uint8_t* rgba;
			if (pal) {
				assert(palTex == image.tex && t[p] < palColors);
				rgba = pal + t[p] * 4;
			} else {
				assert(image.tex->fmt == GPU_RGBA8);
				rgba = t + p * 4;
			}
			memcpy(q->rgba + (i * q->w + j) * 4, rgba, 4);
		}
	}
	return true;
}
bool C2D_DrawImageAtRotated(C2D_Image a,float b,float c,float d,float e,const C2D_ImageTint* f,float g,float h) {
	(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;
	abort(); /* these fixtures use only ordinary, unrotated frames */
}
static Proof draw(int slot, unsigned frame, bool flip) {
	memset(&proof, 0, sizeof(proof));
	animDrawFrame(&gSets[slot].view, 0, frame, 24, 24, 0.9f, flip);
	assert(proof.count == 2 && !pal);
	return proof;
}
static void empty(void) {
	assert(held == 0 && textures == 0 && queued == 0 && !pal);
	for (int i = 0; i < MAX_SETS; i++) assert(!gSets[i].path[0]);
}
static void clear(void) { freeAllSets(); empty(); }

int main(void) {
	Proof ref[3][2][2];
	int old[3];
	unsigned fileStart = fileReads, loadStart = sheetLoads;
	peak = peakTextures = 0;
	for (int row = 1; row <= 3; row++) {
		preloadSet(aPath, row); /* unchanged nonborrowed path, as before the optimization */
		old[row - 1] = loadSet(aPath, row);
		for (unsigned f = 0; f < 2; f++)
			for (unsigned flip = 0; flip < 2; flip++)
				ref[row - 1][f][flip] = draw(old[row - 1], f, flip);
	}
	assert(memcmp(&ref[0][0][0], &ref[1][0][0], sizeof(Proof)) != 0);
	assert(fileReads - fileStart == 3 && sheetLoads - loadStart == 6);
	size_t oldBytes = held, oldPeak = peak, oldTexels = textures;
	clear();

	asyncMode = true;
	fileStart = fileReads; loadStart = sheetLoads;
	peak = peakTextures = 0;
	preloadCharacterPreview(&hero);
	int ownerSlot = loadSet(aPath, 1);
	FeSet* owner = &gSets[ownerSlot];
	assert(owner->previewReady && queued == 0);
	assert(fileReads - fileStart == 1 && sheetLoads - loadStart == 2);
	assert(held < oldBytes && textures * 3 == oldTexels && owner->sheetViews == 2);
	printf("fixture one hero/three palettes: heap payload %zu -> %zu B retained; %zu -> %zu B peak; texels %zu -> %zu B\n",
	       oldBytes, held, oldPeak, peak, oldTexels, textures);
	for (int row = 1; row <= 3; row++) {
		int slot = loadSet(aPath, row);
		assert(slot == loadSetFrom(aPath, row, owner) && gSets[slot].view.paletteRow == row);
		assert(gSets[slot].data.blob == owner->data.blob && gSets[slot].view.sheets == owner->view.sheets);
		for (unsigned f = 0; f < 2; f++)
			for (unsigned flip = 0; flip < 2; flip++) {
				Proof actual = draw(slot, f, flip);
				assert(memcmp(&actual, &ref[row - 1][f][flip], sizeof(actual)) == 0);
			}
	}
	FeCtl control = {.set = -1};
	ctlSetSet(&control, aPath, 1);
	assert(animatorFrame(&control.anim) == 0);
	animatorTick(&control.anim, 0.075f);
	assert(animatorFrame(&control.anim) == 1);
	Animator ticking = control.anim;
	ctlSetSet(&control, aPath, 2);
	assert(control.anim.anim == ticking.anim && control.anim.frame == ticking.frame &&
	       control.anim.delay == ticking.delay);
	assert(fileReads - fileStart == 1 && sheetLoads - loadStart == 2);
	int b = loadSetFrom(bPath, 2, owner);
	int c = loadSetFrom(cPath, 2, owner);
	assert(b >= 0 && c >= 0 && !gSets[b].sheetOwner && !gSets[c].sheetOwner);
	assert(animLoadAllSheets(&gSets[b].view) && animLoadAllSheets(&gSets[c].view));
	dataDecodeFinish();
	assert(gSets[b].view.sheets != owner->view.sheets && gSets[c].view.sheets != owner->view.sheets);
	Proof bp = draw(b, 0, 0), cp = draw(c, 0, 0);
	assert(memcmp(&bp, &ref[1][0][0], sizeof(bp)) != 0 && memcmp(&cp, &ref[1][0][0], sizeof(cp)) != 0);

	/* Owner's row retires, but a control still references a borrowed view. Other paths are independently evicted. */
	FeMenu menu = {.ctl = &control, .count = 1};
	gMenus[0] = &menu;
	for (int i = 0; i < MAX_SETS; i++) gSets[i].pinned = false;
	freeUnusedSets();
	assert(owner->ok && owner->sheetViews == 1 && gSets[control.set].ok && !gSets[b].ok && !gSets[c].ok);
	Proof survived = draw(control.set, 1, 0);
	assert(memcmp(&survived, &ref[1][1][0], sizeof(survived)) == 0);
	gMenus[0] = NULL;
	freeUnusedSets();
	empty();

	/* The exact cache hit wins even if the caller could now lend a healthy backing. */
	asyncMode = false;
	int independent = loadSet(aPath, 2);
	preloadSet(aPath, 1);
	owner = readyPreviewOwner(loadSet(aPath, 1));
	assert(owner && loadSetFrom(aPath, 2, owner) == independent && !gSets[independent].sheetOwner);
	preloadSetFrom(aPath, 3, owner);
	/* A would-be owner that is itself a borrower does not create a borrow chain. */
	assert(!readyPreviewOwner(loadSet(aPath, 3)));
	clear();

	/* Queuing reported success, but one sheet failed on completion. Do not borrow partial backing or its failure. */
	asyncMode = true; failSheet = directTex; failDecode = true;
	preloadSet(aPath, 1);
	ownerSlot = loadSet(aPath, 1);
	assert(gSets[ownerSlot].view.sheetState[1] == 1 && queued == 2);
	assert(!readyPreviewOwner(ownerSlot) && !queued && textures == 32768);
	preloadSetFrom(aPath, 2, NULL);
	dataDecodeFinish();
	assert(!gSets[loadSet(aPath, 2)].sheetOwner);
	Proof recovered = draw(loadSet(aPath, 2), 0, 0);
	assert(memcmp(&recovered, &ref[1][0][0], sizeof(recovered)) == 0);
	clear();
	asyncMode = false; failSheet = directTex; failDense = true;
	preloadSet(aPath, 1);
	assert(!readyPreviewOwner(loadSet(aPath, 1)) && textures == 32768);
	preloadSetFrom(aPath, 2, NULL);
	recovered = draw(loadSet(aPath, 2), 0, 0);
	assert(memcmp(&recovered, &ref[1][0][0], sizeof(recovered)) == 0);
	clear();

	/* A row not selectable in the save does not gain a cache entry. Cancellation checks happen
	   before the sharing barrier, and a pending-but-not-verified owner cannot be borrowed. */
	FeChar locked = hero;
	locked.survivalPalettes[0] = 2;
	preloadCharacterPreview(&locked);
	assert(gSets[1].sheetOwner == &gSets[0]);
	assert(!gSets[2].path[0] && gSets[0].sheetViews == 1 && gSets[1].row == 3);
	clear();
	asyncMode = true;
	quitAt = loops + 2;
	unsigned drains = waits;
	preloadCharacterPreview(&hero);
	assert(queued == 2 && waits == drains && !gSets[0].previewReady && !gSets[1].path[0]);
	assert(loadSetFrom(aPath, 2, &gSets[0]) == 1 && !gSets[1].sheetOwner);
	gPreloadClosing = false;
	quitAt = 0;
	clear();
	asyncMode = false;

	/* Borrower in an earlier slot than its owner: both retire on the first teardown. */
	assert(loadSet("fixture/missing.anm", 1) < 0);
	preloadSet(aPath, 1);
	ownerSlot = loadSet(aPath, 1);
	assert(ownerSlot == 1);
	owner = readyPreviewOwner(ownerSlot);
	freeUnusedSets();
	preloadSetFrom(aPath, 2, owner);
	assert(loadSet(aPath, 2) == 0 && owner->sheetViews == 1);
	clear();

	/* Failed file read/parse and every partial allocation of sheet tables. Same row keeps the normal negative cache;
	   a different row/path still succeeds, and repeated full teardown leaves no running owner or allocation. */
	for (unsigned i = 0; i < 4; i++) {
		failCalloc = i < 3 ? i + 1 : 0;
		failSheetTop = i == 3;
		assert(loadSet(aPath, 1) < 0 && !held && !textures);
		unsigned failedReads = fileReads;
		assert(loadSetFrom(aPath, 1, NULL) < 0 && fileReads == failedReads);
		preloadSet(aPath, 2);
		assert(loadSet(aPath, 2) >= 0);
		clear();
	}
	failRead = true; assert(loadSet(aPath, 1) < 0);
	failFile = true; assert(loadSet(bPath, 1) < 0);
	assert(!held);
	clear();
	for (unsigned pass = 0; pass < 20; pass++) {
		preloadSet(aPath, 1);
		owner = readyPreviewOwner(loadSet(aPath, 1));
		assert(owner);
		preloadSetFrom(aPath, 2, owner);
		preloadSetFrom(aPath, 3, owner);
		preloadSet(bPath, 1);
		FeSet* bOwner = readyPreviewOwner(loadSet(bPath, 1));
		preloadSetFrom(bPath, 2, bOwner);
		assert(owner->sheetViews == 2 && bOwner->sheetViews == 1);
		clear();
		clear();
	}
	printf("PASS pixel/animation parity, exact path/row lookup, async and sync partial failures, four allocation failures, independent owners, 20 repeated teardown cycles (%u reads, %u sheet loads, %u deletes, %u drain calls, %u menu events)\n",
	       fileReads, sheetLoads, deletes, waits, loops);
	return 0;
}
