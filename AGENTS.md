# For AI agents

1. Read `ARCHITECTURE.md`: how the game and its code work, how to add things, how to build and test.
2. Read `CLAUDE.md`: what the owner wants, how to work here, every design decision with its reason, and traps that cost time before. It counts for every agent, not only Claude.
3. Read `PLAYER_FEEDBACK.md` before changing anything about how the game plays.

In short: almost all numbers are in `Config/DefaultGame.ini`. Build with `Tools/Build.ps1`, lay out code with `Tools/Format.ps1`, check with `Tools/Test.ps1`. Never rename an `Id`, as players' saves use them. The repository is public, so keep personal details out of it.
