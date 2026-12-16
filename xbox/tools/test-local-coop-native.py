#!/usr/bin/env python3
"""Native original-app test for opt-in Xbox local co-op. No guest or ISO."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def insert(text, before, new, start, end):
    """Fail closed if an observer anchor changed; never instrument in place."""
    a, b = text.index(start), text.index(end, text.index(start) + len(start))
    scope = text[a:b]
    if scope.count(before) != 1:
        raise ValueError("unexpected observer anchor: " + before)
    return text[:a] + scope.replace(before, new + "\n" + before) + text[b:]


def frontend(text):
    text = insert(text, "\t\tframeEndCtx();",
                  "\t\tproofFront(1, state == TS_TITLE && title >= 0 && gContextFade.state == FADER_FADED_IN, 0, NULL);",
                  "static int runTitle(", "static int runMainMenu(")
    text = insert(text, "\t\tframeEndCtx();",
                  "\t\tproofFront(2, input, gMainMenu.state == MAIN_MENU_MAIN && "
                  "gMainMenu.items[gMainMenu.mainSelection] != MAIN_ITEM_STORY, NULL);",
                  "static int runMainMenu(C3D_RenderTarget* top, int* difficulty, int state, bool fromTitle)\n{",
                  "\nstatic ")
    text = insert(text, "\t\tframeEndCtx();",
                  "\t\tconst int *q = (const int[]){panels[0].state, panels[1].state, panels[2].state, panels[3].state};\n"
                  "\t\tproofFront(4, inputEnabled && local && !gCtx.switching, 0, q);",
                  "static int runCharacterSelect(", "// ---- Preloading ----")
    return text


def game(text):
    text = insert(text, "\tgStory = story != NULL;",
                  "\tproofFront(5, true, party ? party->count : 0, party ? "
                  "(const int[]){party->member[0].seat, party->member[1].seat, "
                  "party->member[2].seat, party->member[3].seat} : NULL);",
                  "bool gameRunParty(", "\nbool gameRun(")
    begin, end = "bool gameRunParty(", "\nbool gameRun("
    call = "\t\t\tcoopInputs(pl, &in, simHeld, simDown, sx, sy);"
    at = text.index(call, text.index(begin))
    if not at < text.index(end, at) or text.count(call) != 1:
        raise ValueError("unexpected input observer anchor")
    after = at + len(call)
    text = text[:after] + "\n\t\t\tproofInput(scene, gCoop.frameInput);" + text[after:]
    text = insert(text, "\t\tstageSetStereo(0);\n\t\tC3D_FrameEnd(0);",
                  "\t\tproofScene(scene, cam, view.x, view.y, gCoop.hud, gCoop.inScene, "
                  "loaded && hasLevel && hudState == 0 && !paused && !gContextLoading && "
                  "!gContextSwitching && !gEnding && !menu.open && quitFade < 0 && "
                  "gContextFade.state == FADER_FADED_IN);",
                  "bool gameRunParty(", "\nbool gameRun(")
    text = insert(text, "\t\thtpDraw(top, st, scene, cam, &view, -1); // (Exit's fade: ContextManager's, drawn with it)",
                  "\t\tproofFront(3, true, 0, NULL);",
                  "static bool runHowToPlay(C3D_RenderTarget* top, int difficulty, bool story)\n{",
                  '\n#include "game_survival.inl"')
    return text


def run():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("stage", type=Path, help="fresh LOCAL_COOP=1 prepared stage (make stage, not XBE)")
    p.add_argument("assets", type=Path, help="privately prepared owned TMN3DS directory")
    p.add_argument("sdl_include", type=Path, help="SDL2 development headers parent")
    p.add_argument("output", type=Path, help="new private run directory; must not exist")
    p.add_argument("--headers", type=Path, help="optional additional Linux compatibility headers")
    p.add_argument("--timeout", type=int, default=255)
    p.add_argument("--asan", action="store_true", help="instrument this private run for address errors")
    p.add_argument("--seats", default="1,2,3,4", help="comma-separated joined seats; keep 1 and select 2–4 pads")
    p.add_argument("--replug-seat", type=int, help="simulate trusted physical identity for one extra joined seat")
    args = p.parse_args()
    try:
        seats = tuple(map(int, args.seats.split(",")))
    except ValueError:
        p.error("--seats must be comma-separated integers")
    if not 2 <= len(seats) <= 4 or seats != tuple(sorted(set(seats))) or seats[0] != 1 or seats[-1] > 4:
        p.error("--seats must be 2 to 4 distinct, ascending seats from 1 to 4, including 1")
    if args.replug_seat is not None and (args.replug_seat == 1 or args.replug_seat not in seats):
        p.error("--replug-seat must name one of the joined seats 2 to 4")
    xbox = Path(__file__).resolve().parents[1]
    stage, assets, sdl, output = (v.resolve() for v in (args.stage, args.assets, args.sdl_include, args.output))
    assert (assets / "level/Stage_01_story.lvl").is_file()
    eq = "stageSetStereo(0);\n\t\tC3D_FrameEnd(0);"
    assert "coopInputs(pl," in (stage / "source/game.c").read_text() and eq in (stage / "source/game.c").read_text()
    output.mkdir(mode=0o700)
    work = output / "run"
    work.mkdir(mode=0o700)
    (work / "TMN3DS").symlink_to(assets, target_is_directory=True)
    (work / "saves").mkdir(mode=0o700)  # Never read or modify any existing saves.
    raw = [stage / "source" / (v + ".c") for v in ("frontend", "game")] + [xbox / "src/runtime.c"]
    instruments = {}
    for path, fn in zip(raw, [frontend, game, None]):
        if path.stem == "runtime":
            original = path.read_text()
            cut = "SDL_RenderPresent(pr);\n#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)"
            assert original.count(cut) == 1
            delta = original.replace(cut, "SDL_RenderPresent(pr); proofPresent(p,w,h,pitch);\n"
                                     "#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)")
            if args.replug_seat:
                # Genuine SDL add/remove and neutral/edge logic; only supply
                # the root identity that a Linux virtual joystick lacks.
                anchor = "  unsigned port=0;\n#ifdef TMNX_XBOX"
                assert delta.count(anchor) == 1
                delta = delta.replace(anchor, "  unsigned port=proofPort(i);\n#ifdef TMNX_XBOX")
        else:
            delta = fn(path.read_text())
        passive = {
            "frontend": "void proofFront(int,int,int,const int*);\n",
            "game": '#include "player.h"\n#include "hud.h"\n'
                    "void proofFront(int,int,int,const int*);\n"
                    "void proofInput(const Scene*,const PlayerInput*);\n"
                    "void proofScene(const Scene*,const StageCamera*,float,float,Hud*const*,unsigned,int);\n",
            "runtime": "#include <stdint.h>\nvoid proofPresent(const uint32_t*,unsigned,unsigned,unsigned);\n"
                       "unsigned proofPort(int);\n",
        }[path.stem]
        # Retain the stage's ../include relative header paths for the two copies.
        diag = output / "observers" / "source"
        diag.mkdir(parents=True, exist_ok=True)
        link = diag.parent / "include"
        if not link.is_symlink():
            link.symlink_to(stage / "include", target_is_directory=True)
        copy = diag / path.name
        copy.write_text(passive + delta)
        instruments[path] = copy
    files = sorted(v for v in (stage / "source").glob("*.c")
                   if v.stem not in ("crash", "drawcall", "libctru_apt", "pal"))
    assert len(files) == 60
    files += [xbox / "render/render.c", xbox / "render/textures.c",
              xbox / "sound/ndsp_xbox.c", xbox / "src/runtime.c",
              xbox / "tools/test-local-coop-native.c"]
    flags = ["cc", "-std=gnu11", "-O1", "-D_GNU_SOURCE", "-D__3DS__", "-DTMNX_LOCAL_COOP",
             "-fno-fast-math", "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections",
             "-Werror=implicit-function-declaration", "-pthread", "-DTMNX_TD_TARGET", "-DTMNX_SCX_DEFLATE"]
    san = ["-g", "-fno-omit-frame-pointer", "-fsanitize=address"] if args.asan else []
    flags += san
    # Copy only the platform-neutral inlines. The Xbox compat directory also
    # contains ABI-specific sys/stat.h and malloc.h, never suitable for glibc.
    inlines = output / "observers/portable-inlines"
    inlines.mkdir()
    for name in ("tmnx-coop-game.inl", "tmnx-coop-input.inl", "tmnx-coop-scene.inl"):
        (inlines / name).symlink_to(xbox / "compat" / name)
    include = [xbox / "include", inlines, stage / "include", stage / "source", xbox / "render",
               xbox / "sound", xbox / "src", sdl / "SDL2", sdl / "x86_64-linux-gnu"]
    if args.headers:
        include.insert(7, args.headers.resolve())
    for i in include:
        flags += ["-I", str(i)]

    def build(path):
        obj = output / (path.stem + ".o")
        log = output / (path.stem + ".log")
        with log.open("wb") as handle:
            r = subprocess.run([*flags, "-c", str(instruments.get(path, path)), "-o", str(obj)],
                               stdout=handle, stderr=subprocess.STDOUT)
        if r.returncode:
            raise RuntimeError(path.name + " failed:\n" + log.read_text()[-5000:])
        return str(obj)

    with ThreadPoolExecutor(3) as pool:
        objects = list(pool.map(build, files))
    exe = output / "native-local-coop"
    subprocess.run(["cc", *san, "-pthread", "-Wl,--gc-sections", "-Wl,--wrap=SDL_Init",
                    "-Wl,--wrap=SDL_GameControllerUpdate", "-o", str(exe), *objects,
                    "-Wl,-l:libSDL2-2.0.so.0", "-lm", "-lz"], check=True)
    pins = {str(path.relative_to(xbox.parent) if path.is_relative_to(xbox.parent) else path.name):
            {"source": digest(path), "observer_copy": digest(instruments[path]) if path in instruments else None}
            for path in files}
    (output / "receipt.json").write_text(json.dumps({
        "scope": "Linux SDL virtual controllers. Original main, no XBE, no emulator, no hardware claim.",
        "joined_seats": seats, "simulated_root_port_replug": args.replug_seat,
        "source": pins, "native_executable": digest(exe), "owned_stage": digest(assets / "level/Stage_01_story.lvl"),
    }, indent=2) + "\n")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy")
    env["TMNX_TEST_ROSTER"] = str(sum(1 << (v - 1) for v in seats))
    env["TMNX_TEST_REPLUG"] = str(args.replug_seat or 0)
    if args.asan:
        env["ASAN_OPTIONS"] = "abort_on_error=1:detect_leaks=0"
    with (output / "native.log").open("wb") as log:
        subprocess.run([str(exe)], cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT,
                       timeout=args.timeout, check=True)
    evidence = (work / "party-proof.txt").read_text()
    assert "PASS original native" in evidence
    labels = ["character-select", "original-e1-fight"]
    if args.replug_seat:
        labels += ["disconnected-roster"]
        assert "PASS virtual physical identity" in evidence
    assert all((work / f"{len(seats)}p-{label}.ppm").stat().st_size > 400 * 240 * 3 for label in labels)
    print(evidence)


if __name__ == "__main__":
    run()
