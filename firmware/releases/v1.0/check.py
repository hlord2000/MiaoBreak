"""Read-only integrity and side check for the Hatsu Direct Enhanced v1.0 pair."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "tools" if (ROOT / "tools").is_dir() else ROOT.parents[1]))
from preflight import export_data, identify
from verify import application, check

PAIR = {
    "left": ("direct-left-enhanced.uf2", "0b53230d520efe1aedf15f5905bbde1d599a0fa896027e639221604653ed7dc6"),
    "right": ("direct-right.uf2", "3d67bf129fb9fa44459e03fb7613a205cd351337d8238496550e6aba4b3bc5dd"),
}


def verify_pair(folder):
    apps = {}
    for side, (name, digest) in PAIR.items():
        raw = (folder / name).read_bytes()
        check(sha256(raw).hexdigest() == digest, f"Incorrect v1.0 file: {name}")
        apps[name] = application(raw, side)
    return apps


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("export", nargs="?", type=Path, help="Private CURRENT.UF2 copy")
    parser.add_argument("--folder", type=Path, default=ROOT, help="Directory containing both UF2s")
    args = parser.parse_args()
    apps = verify_pair(args.folder)
    print("Hatsu v1.0 Direct Enhanced | Both firmware files verified.")
    if args.export:
        data = export_data(args.export.read_bytes())
        side, installed = identify(data, apps)
        name = PAIR[side][0]
        print(f"Recognized {side} half | {installed}")
        if installed == name:
            print("Already matches v1.0. No write needed.")
        elif installed == "working":
            raise ValueError("Legacy installation. Stop and review migration separately.")
        else:
            print(f"Matching v1.0 application for this export: {name}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
