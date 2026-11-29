# The Last Train

A C++17 console rescue game set in a five-floor building. Rescue the passenger and the cat, repair Lift 2, unlock the train key and board at F5-R2. The supplied initial state starts with 100 energy, 50 time and 0 points. Energy and time are capped at 100. The maximum score is 520.

## Build and play

On Ubuntu or WSL, extract the full ZIP. Open a terminal in the inner project folder containing `include/`, `src/`, `data/` and `out/`. Run all commands below from that folder.

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
./last_train
```

At the starting-room prompt, press Enter for F4-R2 or enter a room such as `F4-R1`. Type `help` for the command list. Use `exits` to see connected rooms and `inspect` to search your current room. Use `pause` to save and leave. On the next launch, enter `load` at the starting-room prompt to resume.

## Verify repeatable results

Use a freshly extracted copy for these tests. Playing or replaying commands can replace the files in `out/`. Build the game once with the command above.

1. Run the supplied victory route and keep its final report.

   ```bash
   ./last_train < data/test-victory.txt > /dev/null
   cp out/game_summary.txt out/victory-first.txt
   head -n 5 out/victory-first.txt
   ```

   Expected result:

   ```text
   THE LAST TRAIN
   VICTORY
   Final score = 520
   Remaining energy = 23
   Remaining time = 3
   ```

2. Run the same commands again and compare the entire report, including the action log.

   ```bash
   ./last_train < data/test-victory.txt > /dev/null
   cmp out/victory-first.txt out/game_summary.txt && echo "Victory reports match"
   ```

3. Check that saving, exiting and resuming produces the same final report as the uninterrupted run.

   ```bash
   ./last_train < data/test-pause.txt > /dev/null
   ./last_train < data/test-resume.txt > /dev/null
   cmp out/victory-first.txt out/game_summary.txt && echo "Resumed report matches"
   ```

Each success message means the two files match byte for byte. If a comparison fails, use `diff -u out/victory-first.txt out/game_summary.txt` to see the differing lines.

## Project files

- `include/` and `src/core/` contain the headers and C++ implementation.
- `data/building.txt` defines the map. `data/initial-state.txt` supplies the starting state. The same folder contains command sequences for victory, defeat, emergency lift travel and pause/resume.
- `out/savegame.txt` holds the checkpoint. `out/game_summary.txt` records the final outcome, resources, objectives and action log.
- `docs/` contains the project diagram, flowchart and console screenshot. The presentation is in the project root.
