# DW Afterlife

A free, unofficial fan game about raising a digital creature through many lives, in a world that pushes back. Early prototype.

- Raise one partner. It ages, dies and is reborn with part of its strength.
- Befriend one recruit at a time. It ages too, and when it dies it is gone.
- Fight in real time by giving orders, not by controlling your creatures directly.
- Wild creatures grow stronger and evolve when they beat your team, so a rival can come back changed.

Read the [design](DESIGN.md), or open `docs/ui-mockup.html` in a browser to see the interface direction.

## Original discs

This repository contains no code, art, audio, text or data from any original game. The game reads scenery,
models, animation and pictures from **your own discs**, and converts them only on your computer, into `work/`,
which git ignores. Never commit or share anything from `work/`.

## Play the test build

You need Windows, Unreal Engine 5.3, Visual Studio 2022 build tools, Python 3 with `numpy` and `pillow`, and the
US disc image of Digimon World listed in `games.json`.

    python tools/psxdisc.py <folder with your disc images> dw1
    python tools/dw1_assets.py
    tools\build.bat
    play.bat

Without the converted files the game only shows these instructions.

| Key | |
|---|---|
| WASD or arrows, Shift | Move, walk |
| Tab | Choose a target |
| 1 to 5 | Attack, technique, defend, keep away, your call |
| F, E, R | Give a gift, feed, revive |
| G, Q | Gauntlets, switch between partner and recruit |
| T | Train at a machine in the training ground |
| H | Show the keys |

Developers: `tests/sim_test.cpp` checks the rules without the engine, `tools/check.sh` plays a scripted session
and saves screenshots, and `tools/make_materials.py` rebuilds the materials.

## Status

Nothing here is affiliated with or endorsed by Bandai Namco, Toei Animation or any other rights holder. All
trademarks belong to their owners.
