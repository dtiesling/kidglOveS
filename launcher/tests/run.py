#!/usr/bin/env python3
"""Play through the launcher on the pretend handheld and check what is on screen and on the card.
Needs KG_CORES to point at libretro cores built for this computer. Every scenario has its own
card, so they all run at once. Pictures are kept in KG_SHOTS if set."""
import concurrent.futures as cf, os, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_roms
CORES = os.environ.get("KG_CORES", "/usr/lib/libretro")
NOON = 1798718400                                   # 2026-12-31 12:00
PARENT = "hold START+SELECT 70\nwait 5\n" + "press A\n" * 4 + "wait 5\n"     # the PIN is 5555

class Card:
    def __init__(self, name, roms=True, ini="pin=5555\n"):
        self.name, self.dir = name, Path(tempfile.mkdtemp(prefix="kg-"))
        if roms: make_roms_into(self.dir / "Games")
        if ini: (self.dir / "settings.ini").write_text(ini)
    def run(self, script, now=NOON, **env):
        s = self.dir / "script"
        s.write_text(script.replace("shot ", f"shot {self.dir}/") + "\nend\n")
        e = dict(os.environ, KG_SCRIPT=str(s), KG_FONT=str(HERE / "../assets/Fredoka.ttf"), KG_CORES=CORES,
                 KG_NOW=str(now), ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=0", **env)
        r = subprocess.run([str(HERE / "../kidgloves-test"), str(self.dir)], env=e, text=True, errors="replace",
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=55)
        self.log = r.stdout
        ours = [l for l in r.stdout.splitlines() if "AddressSanitizer" in l or
                ("runtime error" in l and "vendor/" not in l)]
        assert not ours, "\n".join(ours[:5]) + r.stdout[-1500:]
        assert r.returncode in (0, 77), f"exit {r.returncode}\n{r.stdout[-2000:]}"
        return r.returncode
    def pixel(self, shot, x=320, y=240):
        d = (self.dir / shot).read_bytes()
        i = len(d) - 640 * 480 * 3 + (y * 640 + x) * 3
        return tuple(d[i:i + 3])
    def state(self):
        w = (self.dir / "Saves/state.txt").read_text().split()
        return {w[i]: int(w[i + 1]) for i in range(0, len(w), 2)}
    def saves(self): return sorted(p.name for p in (self.dir / "Saves").iterdir())

def make_roms_into(d):
    d.mkdir(parents=True)
    subprocess.run([sys.executable, str(HERE / "make_roms.py"), str(d)], check=True)

def near(got, want, tol=40): return all(abs(a - b) <= tol for a, b in zip(got, want))

SHELF = ["2048", "Colour Hop.gbc", "Forest Walk (Demo).gb", "Ice Slide.sms", "Little_Red_Car (USA).nes",
         "Orange Orchard.gba", "Pocket Party.gg", "Sunny Day.md", "Ocean, The.sfc", "Zipped Forest.zip"]
def goto(name):                                     # the shelf is in name order until something is played
    return "press RIGHT\n" * SHELF.index(name)

def one_game(name, color):
    def t():
        c = Card(name)
        c.run("wait 5\n" + goto(name) + "shot shelf.ppm\npress A\nwait 150\nshot game.ppm\npress MENU\nwait 5\n"
              "shot pause.ppm\npress DOWN\npress A\nwait 10\nshot after.ppm")
        assert near(c.pixel("game.ppm"), color), f"{name}: picture is {c.pixel('game.ppm')}\n{c.log}"
        s = c.saves()
        assert f"{name}.state" in s and f"{name}.pic" in s, s
        assert f"{name}.loading" not in s
        assert (c.dir / "Saves/recent.txt").read_text().splitlines() == [name]
        return c
    t.__name__ = "game " + name
    return t

def first_run():
    c = Card("first", roms=False, ini=None)
    c.run("wait 5\nshot pin.ppm\n" + "press A\n" * 4 + "wait 3\n" + "press RIGHT\n" + "press A\n" * 4 +   # mismatch
          "wait 3\nshot mismatch.ppm\n" + "press A\n" * 8 + "wait 5\nshot clock.ppm\n" + "press UP\npress A\nwait 5\nshot empty.ppm",
          KG_NO_CLOCK="1")
    assert "pin=5555" in (c.dir / "settings.ini").read_text()
    assert near(c.pixel("empty.ppm", 40, 100), (0xe3, 0x9b, 0x2d)), "no shelf after setting up"
    return c

def saves_and_resume():
    c = Card("resume")
    name = "Forest Walk (Demo).gb"
    c.run("wait 5\n" + goto(name) + "press A\nwait 200\npress MENU\nwait 3\npress DOWN\npress A\nwait 5")
    first = (c.dir / f"Saves/{name}.srm").read_bytes()
    # played last, so it is first on the shelf now; start over = the game boots again = counter + 1
    c.run("wait 5\npress A\nwait 60\npress MENU\nwait 3\npress UP\npress A\nwait 3\npress DOWN\nwait 2\nshot sure.ppm\npress A\n"
          "wait 700\npress MENU\nwait 3\npress DOWN\npress A\nwait 5")
    second = (c.dir / f"Saves/{name}.srm").read_bytes()
    assert (second[0] - first[0]) & 255 == 1, f"save counter {first[0]} -> {second[0]}\n{c.log}"
    return c

def daily_limit():
    c = Card("daily", ini="pin=5555\nminutes_per_day=15\n")
    (c.dir / "Saves").mkdir()
    (c.dir / "Saves/state.txt").write_text("day 20261231 used 850 bonus 0 pass 0 volume 50 seen 0\n")
    c.run("wait 5\nshot shelf.ppm\npress A\nwait 600\nshot countdown.ppm\nwait 2700\nshot over.ppm\n"
          "press B\nwait 3\npress A\nwait 60\nshot still.ppm\n" + PARENT + "shot menu.ppm\npress A\nwait 3\npress B\nwait 5\n"
          "press A\nwait 120\nshot again.ppm\npress MENU\nwait 3\npress DOWN\npress A\nwait 5")
    s = c.state()
    assert 900 <= s["used"] <= 910 and s["bonus"] >= 900, s
    assert c.pixel("over.ppm", 320, 200) == c.pixel("still.ppm", 320, 200)
    assert c.pixel("again.ppm", 30, 240) != c.pixel("over.ppm", 30, 240)
    # next morning there is time again
    c.run("wait 5\npress A\nwait 120\npress MENU\nwait 3\npress DOWN\npress A\nwait 5", now=NOON + 86400)
    s = c.state()
    assert s["day"] == 20270101 and s["used"] < 10 and s["bonus"] == 0, s
    return c

def bedtime():
    c = Card("bed", ini="pin=5555\nbedtime=19:30\nwake_up=07:00\n")
    c.run("wait 5\npress A\nwait 120\nshot playing.ppm\nwait 1500\nshot bed.ppm\n", now=NOON + 7 * 3600 + 1780)
    assert c.pixel("bed.ppm", 10, 470) != c.pixel("playing.ppm", 10, 470)
    c.run("wait 5\npress A\nwait 60\nshot refused.ppm", now=NOON + 11 * 3600)
    assert c.pixel("refused.ppm", 320, 440) == c.pixel("bed.ppm", 320, 440) or near(c.pixel("refused.ppm", 10, 470), c.pixel("bed.ppm", 10, 470), 3)
    return c

def wrong_pin():
    c = Card("pin")
    c.run("hold START+SELECT 70\nwait 5\npress LEFT\n" + "press A\n" * 4 + "wait 3\nshot wrong.ppm\npress B\nwait 5\nshot shelf.ppm")
    assert (c.dir / "settings.ini").read_text() == "pin=5555\n"
    return c

def parent_settings():
    c = Card("parent")
    c.run(PARENT + "press DOWN\npress RIGHT\npress RIGHT\n"            # 30 minutes
          "press DOWN\npress RIGHT\npress RIGHT\n"                     # bedtime 5:15 pm
          "press DOWN\npress DOWN\npress LEFT\npress LEFT\n"           # volume 50
          "press DOWN\npress DOWN\npress A\nwait 3\npress DOWN\npress A\nwait 2\nshot hide.ppm\npress B\nwait 2\n"
          "shot menu.ppm\npress B\nwait 5\nshot shelf.ppm")
    ini = (c.dir / "settings.ini").read_text()
    for want in ("minutes_per_day=30", "bedtime=17:15", "wake_up=07:00", "loudest_volume=50", "hide=Colour Hop.gbc", "pin=5555"):
        assert want in ini, f"no {want} in\n{ini}"
    c.run("wait 5\npress RIGHT\npress A\nwait 60")                      # second on the shelf skips the hidden one
    assert (c.dir / "Saves/recent.txt").read_text().startswith("Forest Walk"), "hidden game still on the shelf"
    return c

def broken_games():
    c = Card("broken", roms=False)
    g = c.dir / "Games"; g.mkdir()
    (g / "Bad Zip.zip").write_bytes(b"PK\x03\x04" + b"\xff" * 400)
    z = c.dir / "ok"; make_roms_into(z)
    d = bytearray((z / "Zipped Forest.zip").read_bytes()); d[120] ^= 0xFF; (g / "Damaged.zip").write_bytes(d)
    (g / "Empty.nes").write_bytes(b"")
    (g / "Noise.nes").write_bytes(os.urandom(5000))
    c.run("wait 5\npress RIGHT\npress A\nwait 40\nshot oops.ppm\nwait 200\npress RIGHT\npress RIGHT\npress A\nwait 250\nshot shelf.ppm")
    return c

def crash_on_resume():
    """A saved moment that was being loaded when things went wrong must not be tried again."""
    c = Card("trap")
    s = c.dir / "Saves"; s.mkdir()
    n = "Forest Walk (Demo).gb"
    (s / f"{n}.state").write_bytes(b"junk" * 100); (s / f"{n}.loading").write_bytes(b"x")
    c.run("wait 5\n" + goto(n) + "press A\nwait 250\nshot game.ppm\npress MENU\nwait 3\npress DOWN\npress A\nwait 3")
    assert f"{n}.state.bad" in c.saves() and f"{n}.loading" not in c.saves(), c.saves()
    return c

def nap_and_power():
    c = Card("nap")
    r = c.run("wait 5\npress A\nwait 100\npress POWER\nwait 20\nshot dark.ppm\npress POWER\nwait 30\nshot awake.ppm\n"
              "press POWER\nwait 6000\nshot never.ppm")
    assert c.pixel("dark.ppm", 10, 10) == (0, 0, 0) and c.pixel("awake.ppm") != (0, 0, 0)
    assert r == 0 and not (c.dir / "never.ppm").exists(), "did not power off after a long nap"
    assert "builtin~2048.state" in c.saves()
    return c

def empty_battery():
    c = Card("battery")
    r = c.run("wait 5\npress A\nwait 100\nbattery 2\nwait 600\nshot never.ppm")
    assert r == 0 and not (c.dir / "never.ppm").exists() and "builtin~2048.state" in c.saves()
    return c

GAMES = {"Colour Hop.gbc": (0, 255, 0), "Forest Walk (Demo).gb": None, "Ice Slide.sms": (0, 255, 255),
         "Little_Red_Car (USA).nes": (190, 40, 20), "Orange Orchard.gba": (255, 130, 0), "Pocket Party.gg": (255, 0, 255),
         "Sunny Day.md": (255, 255, 0), "Ocean, The.sfc": (0, 0, 255), "Zipped Forest.zip": (0, 255, 0)}
CORE = {"gb": "gambatte", "gbc": "gambatte", "zip": "gambatte", "nes": "fceumm", "gba": "mgba", "sfc": "snes9x"}

def main():
    tests = [first_run, saves_and_resume, daily_limit, bedtime, wrong_pin, parent_settings, broken_games,
             crash_on_resume, nap_and_power, empty_battery]
    skipped = []
    for n, col in GAMES.items():
        core = CORE.get(n.rsplit(".", 1)[1], "genesis_plus_gx")
        if not col: continue
        (tests.append(one_game(n, col)) if os.path.exists(f"{CORES}/{core}_libretro.so") else skipped.append(f"{n} (no {core})"))
    failed = 0
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        jobs = {ex.submit(t): t.__name__ for t in tests}
        for j in cf.as_completed(jobs):
            try:
                c = j.result(); print("ok   ", jobs[j])
                if os.environ.get("KG_SHOTS"):
                    for p in c.dir.glob("*.ppm"):
                        shutil.copy(p, Path(os.environ["KG_SHOTS"]) / f"{jobs[j].replace(' ', '_')}-{p.name}")
                shutil.rmtree(c.dir)
            except Exception as e:
                failed += 1; print("FAIL ", jobs[j], "\n     ", type(e).__name__, str(e)[:2500])
    for s in skipped: print("SKIP ", s)
    sys.exit(bool(failed))
if __name__ == "__main__": main()
