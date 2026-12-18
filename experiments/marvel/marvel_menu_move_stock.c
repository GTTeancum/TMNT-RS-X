#include "marvel_menu_move_stock.h"

#include <math.h>

static float length_squared(float x, float y)
{
    volatile float xx = x * x, yy = y * y;
    return xx + yy;
}

MarvelMenuPad marvel_menu_pad_project(MarvelMenuRawPad raw)
{
    MarvelMenuPad pad = {0};
    if (!raw.connected)
        return pad;
    pad.connected = true;
    for (int i = 0; i < MARVEL_MENU_CARDINALS; ++i)
        pad.dpad[i] = raw.dpad[i];
    float x = (float)raw.left_x / 32767.f;
    float y = (float)raw.left_y / -32767.f;
    const float radial = 0.239532470703125f;
    const float length = (float)sqrt((double)length_squared(x, y));
    if (length <= radial)
        return pad;
    const float scale = ((length - radial) / (1.f - radial)) / length;
    x *= scale;
    y *= scale;
    const float d2 = length_squared(x, y);
    if (d2 > 1.f) {
        const float inverse = 1.f / (float)sqrt((double)d2);
        x *= inverse;
        y *= inverse;
    }
    pad.x = x;
    pad.y = y;
    return pad;
}

static float signed_component(const MarvelMenuPad *pad, int dir)
{
    switch (dir) {
    case MARVEL_MENU_UP: return pad->y;
    case MARVEL_MENU_DOWN: return -pad->y;
    case MARVEL_MENU_LEFT: return -pad->x;
    default: return pad->x;
    }
}

static bool held(const MarvelMenuPad *pad, const MarvelMenuMoveRow *row, int dir)
{
    return (pad->connected && pad->dpad[dir]) ||
           signed_component(pad, dir) > row->deadzone;
}

static float read_action(MarvelMenuRepeat *repeat, const MarvelMenuMoveRow *row,
    bool reset, const MarvelMenuPad *previous, const MarvelMenuPad *current, int dir)
{
    if (repeat->armed && repeat->remaining <= 0.f) {
        repeat->remaining += row->repeat_delay;
        return !reset && held(current, row, dir) ? 1.f : 0.f;
    }
    if (reset)
        return 0.f;
    const bool digital_edge = current->connected && current->dpad[dir] &&
                              !previous->dpad[dir];
    const bool stick_edge = signed_component(current, dir) > row->deadzone &&
                            signed_component(previous, dir) < row->deadzone;
    if (digital_edge || stick_edge)
        repeat->armed = true, repeat->remaining = row->initial_delay;
    return (digital_edge || stick_edge) ? 1.f : 0.f;
}

void marvel_menu_move_just(MarvelMenuMoveRepeat *repeat,
    const MarvelMenuMoveRow rows[MARVEL_MENU_CARDINALS],
    const bool action_reset[MARVEL_MENU_CARDINALS],
    const MarvelMenuPad *previous, const MarvelMenuPad *current,
    float *x, float *y)
{
    /* Stock GetDirection reads and mutates Right, Left, Up, Down in that order. */
    const int order[] = { MARVEL_MENU_RIGHT, MARVEL_MENU_LEFT,
                         MARVEL_MENU_UP, MARVEL_MENU_DOWN };
    float out[MARVEL_MENU_CARDINALS];
    for (int i = 0; i < MARVEL_MENU_CARDINALS; ++i) {
        const int d = order[i];
        out[d] = read_action(&repeat->row[d], &rows[d], action_reset[d],
                             previous, current, d);
    }
    *x = out[MARVEL_MENU_RIGHT] - out[MARVEL_MENU_LEFT];
    *y = out[MARVEL_MENU_UP] - out[MARVEL_MENU_DOWN];
}

void marvel_menu_move_tick(MarvelMenuMoveRepeat *repeat,
    const MarvelMenuMoveRow rows[MARVEL_MENU_CARDINALS],
    const MarvelMenuPad *current, float dt)
{
    for (int d = MARVEL_MENU_UP; d < MARVEL_MENU_CARDINALS; ++d) {
        MarvelMenuRepeat *r = &repeat->row[d];
        if (!r->armed)
            continue;
        if (held(current, &rows[d], d))
            r->remaining -= dt;
        else
            r->armed = false;
    }
}
