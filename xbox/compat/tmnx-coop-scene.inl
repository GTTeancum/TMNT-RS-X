/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Algorithms shared by the actual Xbox game loop and its host test. */

static bool coopCameraTarget(const Scene* scene, float* x, float* y)
{
	float minX = 0, maxX = 0, minY = 0, maxY = 0;
	bool any = false;
	for (int i = 0; i < scene->playerCount; i++) {
		const Player* p = scene->players[i];
		if (!p->c.obj.active || !playerShouldCameraTarget(p)) continue;
		const float px = p->c.obj.pos.x, py = p->c.obj.pos.y - p->c.floorHeight;
		minX = any ? fminf(minX, px) : px; maxX = any ? fmaxf(maxX, px) : px;
		minY = any ? fminf(minY, py) : py; maxY = any ? fmaxf(maxY, py) : py;
		any = true;
	}
	*x = (minX + maxX) * 0.5f;
	*y = (minY + maxY) * 0.5f;
	return any;
}

static bool coopSceneWiped(const Scene* scene)
{
	if (!scene || !scene->playerCount || scene->localPlayerCount < 2 || scene->localPlayerCount > SCENE_MAX_PLAYERS)
		return false;
	for (unsigned id = 0; id < scene->localPlayerCount; id++) {
		const Player* p = scene->localPlayers[id];
		if (!p || p->lifeCount > 0 || (scenePlayerById(scene, (int)id) && !playerIsInStateKO(p))) return false;
	}
	return true;
}
