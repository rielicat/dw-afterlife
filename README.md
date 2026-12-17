# DW Afterlife

A free, unofficial fan game about raising a digital creature through many lives, in a world that keeps living
without you. Early prototype.

- Raise one partner. It ages, dies and is reborn with part of its strength.
- Befriend one recruit at a time. It ages too, and when it dies it is gone.
- Fight in real time by giving orders, not by controlling your creatures directly.
- Wild creatures forage, fight, gain experience and evolve from what they do.

Read the [design](DESIGN.md), or open `docs/ui-mockup.html` in a browser to see the interface direction.

## Original discs

This repository contains no code, art, audio, text or data from any original game. The finished game will need
your own discs, and reads them only on your computer.

`tools/psxdisc.py` verifies and unpacks supported US discs into `work/`, which git ignores:

    python tools/psxdisc.py <folder with your disc images>

It expects the file names and checksums listed in `games.json`. Never commit or share anything from `work/`.

## Status

Nothing here is affiliated with or endorsed by Bandai Namco, Toei Animation or any other rights holder. All
trademarks belong to their owners.
