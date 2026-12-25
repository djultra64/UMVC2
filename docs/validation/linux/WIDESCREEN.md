# Widescreen and local modes · December 15, 2026

This report describes an earlier build. [Version 0.3.2](../../releases/0.3.2.md) includes local Ultimate on Windows and Linux.

- The archived local branch `archive/ultimate-paused` at `2f9d0cf` holds L01–L19 plus the unfinished Arcade experiments. The active menu opens Original. JWong has no menu path. Ultimate stays on the same screen when pressed. Balance, playtesting and the future direction of Ultimate are on hold.
- Removed the crop from configuration, runtime environment, window presentation, captures and the video page. Full canvas and wide gauges are unconditional. Fit and integer scaling preserve proportions. Internal camera and gameplay coordinates and central simulation checks remain native.
- All 23 i686 CTests passed. Two 940-frame replays, menu-edge checks, VMU creation, difficulty persistence, Training, Score Attack, Score Ranking and the shop passed with `linux_baseline.py GAME DISC --local-menu`. Used disposable cards, SDL dummy and private USA data. Inspected the widescreen menu, unavailable entry, video page, selection and live fight. The fighter gauges sit near the sides and the timer stays centered. No physical controllers or desktop interaction.
