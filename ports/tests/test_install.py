"""Check the Linux CMake install and a repeat install over player-owned files."""
from pathlib import Path
import subprocess
import sys
import tempfile


def require(condition, description):
    if not condition:
        raise SystemExit(description)


def make_profile(root):
    player_data = {
        "umvc2.cfg": b"volume = 37\n",
        "savegame.bin": bytes(range(256)) * 512,
        "umvc2_colors.json": b'{"version":1}\n',
        "mods/fighters/player-data": b"player fighter disc",
        "mods/music/stages/training.wav": b"player song",
        "mods/music/character_select.flac": b"player selection song",
        "disc/player-data": b"player disc",
    }
    for name, data in player_data.items():
        path = root / name
        if name != "umvc2.cfg":
            require(not path.exists(), f"Unexpected packaged player file {name}")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return player_data


def check_install(cmake, build, netplay):
    with tempfile.TemporaryDirectory(prefix="mvc2 install ") as tmp:
        root = Path(tmp) / "Juego de prueba á"
        command = [cmake, "--install", build, "--prefix", str(root)]
        subprocess.run(command, check=True)
        expected = ["umvc2", "PLAYING.md", "umvc2.cfg", "licenses/dr_libs.txt"]
        stages = root / "mods/music/stages"
        require(stages.is_dir() and not any(stages.iterdir()), "Expected an empty stage music folder")
        require(not list(root.rglob("*.pdf")), "The instructions belong in Music options")
        if netplay:
            expected += ["umvc2-relay", "licenses/GekkoNet.txt", "licenses/zpp_bits.txt", "licenses/Monocypher.txt"]
        for name in expected:
            path = root / name
            require(path.is_file() and path.stat().st_size, f"Missing or empty installation file {name}")
        with (root / "umvc2").open("rb") as game:
            require(game.read(5) == b"\x7fELF\x01", "Expected a 32-bit Linux game")
        require(not list(root.rglob("test_*")), "Test files leaked into the installation")
        player_data = make_profile(root)
        subprocess.run(command, check=True)
        for name, data in player_data.items():
            require((root / name).read_bytes() == data, f"Upgrade replaced {name}")
        (root / "umvc2.cfg").rename(root / "mvc2.cfg")
        subprocess.run(command, check=True)
        require(not (root / "umvc2.cfg").exists(), "Sample settings hid an older profile before migration")
        require((root / "mvc2.cfg").read_bytes() == player_data["umvc2.cfg"], "Legacy settings changed")


if __name__ == "__main__":
    check_install(sys.argv[1], sys.argv[2], sys.argv[3] == "1")
