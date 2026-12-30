"""Play the stages of a game clone and save state and screenshots. Used by manbow.py.

    manbow_probe.py <game> <output> <symbols> <stages> <checkpoints>

The lists are separated by commas. It uses the harness of the game
(tools/mdrun.py): the test menu selects the stage, with automatic fire.
"""
import sys
import tempfile
from pathlib import Path


def main() -> None:
    game, output = Path(sys.argv[1]), Path(sys.argv[2])
    names = sys.argv[3].split(",")
    stages = [int(value) for value in sys.argv[4].split(",")]
    checkpoints = [int(value) for value in sys.argv[5].split(",")]
    sys.path.insert(0, str(game / "tools"))
    import mdrun

    symbols = {}
    for line in (game / "out/nm.txt").read_text().splitlines():
        parts = line.split()
        name = parts[-1].split(".")[0] if len(parts) == 4 else None
        if name in names:
            symbols[name] = (int(parts[0], 16) & 0xFFFF, int(parts[1], 16))
    missing = sorted(set(names) - symbols.keys())
    if missing:
        raise SystemExit(f"symbols not found: {', '.join(missing)}")

    last = max(checkpoints)
    for stage in stages:
        script = ",".join([mdrun.menu_route(stage, auto=True), f"200-{last}:a",
                           *(f"ram@{frame},shot@{frame}" for frame in checkpoints)])
        with tempfile.TemporaryDirectory(prefix="manbow-probe-") as temporary:
            run = mdrun.run(last + 1, script, Path(temporary), start_game=False)
            for frame in checkpoints:
                ram = mdrun.load_ram(run / f"ram_{frame}.bin")
                for name, (address, size) in symbols.items():
                    (output / f"stage{stage}_{frame}_{name}.bin").write_bytes(
                        ram[address:address + size])
                (output / f"stage{stage}_{frame}.ppm").write_bytes(
                    (run / f"shot_{frame}.ppm").read_bytes())
        print(f"stage {stage} done", flush=True)


if __name__ == "__main__":
    main()
