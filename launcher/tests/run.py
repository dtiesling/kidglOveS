#!/usr/bin/env python3
"""Play through the launcher on the pretend handheld and check what is on screen and on the card.
Needs KG_CORES to point at libretro cores built for this computer. Every scenario has its own
card, so they all run at once. Pictures are kept in KG_SHOTS if set."""
import concurrent.futures as cf, os, shutil, struct, subprocess, sys, tempfile, zipfile, zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_roms
CORES = os.environ.get("KG_CORES", "/usr/lib/libretro")
NOON = 1798718400                                   # 2026-12-31 12:00
PARENT = "hold START+SELECT 70\nwait 5\n" + "press A\n" * 4 + "wait 5\n"     # the PIN is 5555

class Card:
    def __init__(self, name, roms=True, ini="pin=5555\n"):
        self.second = None                              # folder of a second card, if there is one
        self.name, self.dir = name, Path(tempfile.mkdtemp(prefix="kg-"))
        if roms: make_roms_into(self.dir / "Games")
        if ini: (self.dir / "settings.ini").write_text(ini)
    def run(self, script, now=NOON, **env):
        s, tmp = self.dir / "script", self.dir / ".tmp"
        tmp.mkdir(exist_ok=True)
        s.write_text(script.replace("shot ", f"shot {self.dir}/") + "\nend\n")
        e = dict(os.environ, KG_SCRIPT=str(s), KG_FONT=str(HERE / "../assets/Fredoka.ttf"), KG_CORES=CORES, KG_TMP=str(tmp),
                 KG_NOW=str(now), ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=0", **env)
        r = subprocess.run([str(HERE / "../kidgloves-test"), str(self.dir), *([str(self.second)] if self.second else [])], env=e, text=True, errors="replace",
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
        c.run("wait 5\n" + goto(name) + "shot shelf.ppm\npress A\nwait 150\nshot game.ppm\npress MENU\nwait 3\nshot after.ppm")
        assert near(c.pixel("game.ppm"), color), f"{name}: picture is {c.pixel('game.ppm')}\n{c.log}"
        s = c.saves()
        assert f"{name}.state" in s and f"{name}.pic" not in s and f"{name}.photo" not in s, s
        assert f"{name}.loading" not in s
        assert (c.dir / "Saves/recent.txt").read_text().splitlines() == [name]
        assert near(c.pixel("after.ppm", 10, 470), c.pixel("shelf.ppm", 10, 470), 2), "MENU did not go straight to the shelf"
        c.run("wait 5\npress A\nwait 60\nshot again.ppm\npress MENU\nwait 3")
        assert "going on where it was left" in c.log, f"{name}: did not pick up again\n{c.log}"
        assert near(c.pixel("again.ppm"), color)
        return c
    t.__name__ = "game " + name
    return t

# One of each other kind: where it goes, what to put there, the emulator, and the colour it fills the screen with.
# None: these can't fill the screen that easily, so it is enough that they run, draw something (or not), and go on.
MORE = {
    "Virtual Boy": ("Red Room.vb", make_roms.virtual_boy, "mednafen_vb", (240, 0, 0)),
    "Famicom Disk System": ("Disk Day.fds", make_roms.famicom_disk, "fceumm", (190, 40, 20)),
    "SG-1000": ("Old Friend.sg", make_roms.sg, "genesis_plus_gx", (220, 80, 80)),
    "32X": ("Big Add-on.32x", make_roms.md, "picodrive", (255, 255, 0)),
    "PC Engine": ("Tiny Card.pce", make_roms.pc_engine, "mednafen_pce_fast", (255, 0, 0)),
    "Neo Geo": ("Big Cart.neo", make_roms.neo_geo, "geolith", (0, 255, 0)),
    "Neo Geo Pocket": ("Click Stick.ngc", make_roms.neo_pocket, "mednafen_ngp", (255, 0, 0)),
    "Atari 2600": ("Woodgrain.a26", make_roms.atari2600, "stella2014", "red"),
    "Atari 5200": ("Trak.a52", make_roms.atari5200, "a5200", "red"),
    "Atari 7800": ("Pro.a78", make_roms.atari7800, "prosystem", "red"),
    "Lynx": ("Wild Cat.lnx", make_roms.lynx, "handy", (0, 255, 0)),
    "WonderSwan": ("Sideways.ws", make_roms.wonderswan, "mednafen_wswan", (255, 255, 255)),
    "ColecoVision": ("Green Knob.col", make_roms.coleco, "gearcoleco", (40, 200, 70)),
    "Intellivision": ("Gold Disc.int", make_roms.intellivision, "freeintv", None),
    "Odyssey 2": ("Keyboard.bin", lambda: bytes(2048), "o2em", None),
    "Vectrex": ("Lines.vec", make_roms.vectrex, "vecx", None),
}
DISCS = {
    "PlayStation": (make_roms.playstation, 2, 0, "pcsx_rearmed", (0, 255, 0)),
    "Mega CD": (make_roms.mega_cd, 1, 0, "genesis_plus_gx", (255, 255, 0)),
    "PC Engine CD": (make_roms.pc_engine_cd, 1, 300, "mednafen_pce_fast", (255, 0, 0)),
}

def played(c, id, color):
    """Play the only game on the card, leave, and go on."""
    c.run("wait 5\nshot shelf.ppm\npress RIGHT\npress A\nwait 400\nshot game.ppm\npress MENU\nwait 3\nshot after.ppm")
    def right(shot):
        p = c.pixel(shot, 320, 200)
        return p[0] > 90 and p[0] > 1.5 * max(p[1:]) if color == "red" else color is None or near(p, color, 60)
    assert right("game.ppm"), f"{id}: picture is {c.pixel('game.ppm', 320, 200)}\n{c.log}"
    flat = id.replace("/", "~")
    assert f"{flat}.state" in c.saves() and f"{flat}.loading" not in c.saves(), f"{c.saves()}\n{c.log}"
    assert (c.dir / "Saves/recent.txt").read_text().splitlines() == [id]
    c.run("wait 5\npress A\nwait 200\nshot again.ppm\npress MENU\nwait 3")
    assert "going on where it was left" in c.log, f"{id}: did not pick up again\n{c.log}"
    assert right("again.ppm"), f"{id}: picture is {c.pixel('again.ppm', 320, 200)} after going on"

def other_game(system):
    def t():
        name, make, core, color = MORE[system]
        c = Card(system, roms=False)
        make_roms.bios_into(c.dir / "BIOS")
        folder = system if name.endswith(".bin") else "Mine"           # only .bin needs the console's name on the folder
        (c.dir / "Games" / folder).mkdir(parents=True)
        (c.dir / "Games" / folder / name).write_bytes(make())
        played(c, f"{folder}/{name}", color)
        return c
    t.__name__ = "game " + system
    return t

def disc_game(system):
    def t():
        make, mode, before, core, color = DISCS[system]
        c = Card(system, roms=False)
        make_roms.bios_into(c.dir / "BIOS")
        make_roms.disc_into(c.dir / "Games/Mine", "Shiny", make(), mode, before)
        played(c, "Mine/Shiny.cue", color)
        return c
    t.__name__ = "disc " + system
    return t

def which_console():
    """Discs say what they are for, a folder decides when they can't, and their parts are not games."""
    c = Card("which", roms=False)
    g = c.dir / "Games"
    for n, (make, mode, before, _, _) in DISCS.items(): make_roms.disc_into(g / "Discs", n, make(), mode, before)
    make_roms.disc_into(g / "Discs", "Neo Geo CD", make_roms.neo_geo_cd(), 1)
    make_roms.disc_into(g / "Discs", "Saturn", b"SEGA SEGASATURN ".ljust(40 * 2048, b"\0"), 1)            # not one we can play
    (g / "Discs/Plain.iso").write_bytes(make_roms.playstation())
    for f in ("Sega CD", "TurboGrafx-CD", "Whatever"):
        (g / f).mkdir(); (g / f / f"{f} disc.chd").write_bytes(b"MComprHD")
    make_roms.disc_into(g / "Two", "Two 1", make_roms.playstation(), 2)
    make_roms.disc_into(g / "Two", "Two 2", make_roms.playstation(), 2)
    (g / "Two/Two.m3u").write_text("#EXTM3U\r\nTwo 1.cue\r\ntwo 2.CUE\r\n")
    for f, n in ("ATARI 2600", "Rocks.bin"), ("Genesis/Racing", "Fast.bin"), ("Mattel Intellivision", "Run.rom"), ("Stuff", "Junk.bin"), ("PlayStation", "Loose.bin"):
        (g / f).mkdir(parents=True, exist_ok=True); (g / f / n).write_bytes(b"x" * 2048)
    with zipfile.ZipFile(g / "ATARI 2600/Zipped.zip", "w") as z: z.writestr("zipped.bin", b"y" * 2048)
    c.run("wait 5", KG_LIST="1")
    got = {l.split("\t")[1]: l.split("\t")[2] for l in c.log.splitlines() if l.startswith("game\t")}
    want = {"builtin/2048": "Built in", "Discs/PlayStation.cue": "PlayStation", "Discs/Mega CD.cue": "Mega CD", "Discs/PC Engine CD.cue": "PC Engine CD",
            "Discs/Neo Geo CD.cue": "Neo Geo CD", "Discs/Plain.iso": "PlayStation", "Sega CD/Sega CD disc.chd": "Mega CD",
            "TurboGrafx-CD/TurboGrafx-CD disc.chd": "PC Engine CD", "Whatever/Whatever disc.chd": "PlayStation", "Two/Two.m3u": "PlayStation",
            "ATARI 2600/Rocks.bin": "Atari 2600", "ATARI 2600/Zipped.zip": "Atari 2600", "Genesis/Racing/Fast.bin": "Mega Drive",
            "Mattel Intellivision/Run.rom": "Intellivision"}
    assert got == want, "\n".join(f"{k}: {got.get(k)}, not {want.get(k)}" for k in got.keys() | want.keys() if got.get(k) != want.get(k)) + c.log
    return c

def second_disc():
    """SELECT + L2 + R2 changes discs, and the game goes on with the one that was in."""
    c = Card("second", roms=False)
    g = c.dir / "Games"
    for i in (1, 2): make_roms.disc_into(g, f"Trip {i}", make_roms.playstation(), 2)
    (g / "Trip.m3u").write_text("Trip 1.cue\nTrip 2.cue\n")
    c.run("wait 5\npress RIGHT\npress A\nwait 300\nshot one.ppm\nhold SELECT+L2+R2 10\nwait 20\nshot two.ppm\nwait 300\nshot later.ppm\npress MENU\nwait 3")
    assert near(c.pixel("two.ppm", 320, 216), (0xff, 0xc8, 0x3d)), f"does not say so: {c.pixel('two.ppm', 320, 216)}\n{c.log}"
    assert near(c.pixel("later.ppm", 320, 216), (0, 255, 0))
    assert (c.dir / "Saves/Trip.m3u.disc").read_text() == "2\n"
    c.run("wait 5\npress A\nwait 100\nshot again.ppm\npress MENU\nwait 3")
    assert "Trip.m3u: disc 2" in c.log and "going on where it was left" in c.log, c.log
    return c

def missing_bios():
    """A game that needs a file from the real console says so, and is not taken for a broken one."""
    c = Card("bios", roms=False)
    (c.dir / "Games").mkdir()
    (c.dir / "Games/Knob.col").write_bytes(make_roms.coleco())
    c.run("wait 5\npress RIGHT\npress A\nwait 5\nshot sorry.ppm\nwait 300\nshot shelf.ppm")
    assert near(c.pixel("sorry.ppm", 320, 160), (0xef, 0x53, 0x50)), "nothing about the missing file"
    assert not (c.dir / "Saves/recent.txt").exists() and (c.dir / "BIOS").is_dir()
    return c

def own_saves():
    """Some emulators write saves themselves, when the game is taken out. They must end up on the card, one folder per game."""
    if not os.path.exists(f"{CORES}/geolith_libretro.so"): return Card("own", roms=False)
    c = Card("own", roms=False)
    make_roms.bios_into(c.dir / "BIOS")
    (c.dir / "Games").mkdir()
    with zipfile.ZipFile(c.dir / "Games/Big Cart.zip", "w", zipfile.ZIP_DEFLATED) as z: z.writestr("x.neo", make_roms.neo_geo())
    c.run("wait 5\npress RIGHT\npress A\nwait 60\npress MENU\nwait 3")
    d = c.dir / "Saves/Big Cart.zip.files"
    assert d.is_dir() and any(p.name.startswith("Big Cart.") for p in d.iterdir()), f"{c.saves()} {list(d.iterdir()) if d.is_dir() else ''}\n{c.log}"
    return c

def first_run():
    """A brand-new card goes straight to the games; the PIN and clock wait for a grown-up."""
    c = Card("first", roms=False, ini=None)
    c.run("wait 5\nshot boot.ppm\npress A\nwait 60\npress MENU\nwait 5\nhold START+SELECT 70\nwait 5\nshot pin.ppm\n" + "press A\n" * 4 +
          "wait 3\npress RIGHT\n" + "press A\n" * 4 + "wait 3\nshot mismatch.ppm\n" + "press A\n" * 8 +
          "wait 5\nshot clock.ppm\npress UP\npress A\nwait 5\nshot menu.ppm\npress B\nwait 5\nshot shelf.ppm", KG_NO_CLOCK="1")
    assert near(c.pixel("boot.ppm", 40, 150), (0xf0, 0xa5, 0x3a)), "the games are not the first thing on screen"
    assert "pin=5555" in (c.dir / "settings.ini").read_text()
    return c

def hello():
    """The mitten waves while the card is made ready, and not a moment longer."""
    red, shelf = (0xef, 0x53, 0x50), (0xf0, 0xa5, 0x3a)
    c = Card("hello", roms=False)
    ready = c.dir / "card-ready"
    c.run("wait 50\nshot hello.ppm", KG_READY=str(ready))
    assert near(c.pixel("hello.ppm", 320, 110), red), "no mitten"
    assert not (c.dir / "Saves").exists(), "the card was used before it was ready"
    ready.write_text("ok\n")
    c.run("wait 1\nshot shelf.ppm\nwait 3\nshot shelf.ppm", KG_READY=str(ready))
    assert near(c.pixel("shelf.ppm", 40, 150), shelf), "still not at the games"
    ready.write_text("trouble\n")
    c.run("wait 5\nshot trouble.ppm\nwait 700\nshot after.ppm", KG_READY=str(ready))
    assert near(c.pixel("trouble.ppm", 320, 90), red), "nothing about the trouble with the card"
    assert near(c.pixel("after.ppm", 40, 150), shelf), "the games do not come after it"
    return c

def kept_covers():
    """A cover is unpacked once. A changed picture counts."""
    c = Card("covers", roms=False)
    png(c.dir / "Games/2048.png", (0, 0, 255), 50, 70)
    look = lambda: (c.run("wait 5\nshot shelf.ppm"), c.pixel("shelf.ppm", 116, 200))[1]
    first = look()
    assert near(first, (0, 0, 255)) and "builtin~2048.tile" in c.saves(), c.saves()
    tile = c.dir / "Saves/builtin~2048.tile"
    d = bytearray(tile.read_bytes()); d[-180 * 135 * 3:] = bytes((9, 99, 9)) * (180 * 135); tile.write_bytes(d)
    assert look() == (9, 99, 9), "the kept cover is not used"
    png(c.dir / "Games/2048.png", (255, 0, 0), 60, 84)
    assert near(look(), (255, 0, 0)), "a new picture does not show"
    tile.write_bytes(b"cut off")
    assert near(look(), (255, 0, 0)), "a damaged one is in the way"
    return c

def saves_and_resume():
    c = Card("resume")
    # 2048: make some moves, leave with MENU, power off, start again: the same board must be there
    c.run("wait 5\npress A\nwait 60\npress START\nwait 30\n" + "press LEFT\nwait 20\npress DOWN\nwait 20\n" * 4 +
          "wait 60\nshot left.ppm\npress MENU\nwait 5")
    c.run("wait 5\npress A\nwait 60\nshot back.ppm\npress MENU\nwait 5")
    left, back = (c.dir / "left.ppm").read_bytes(), (c.dir / "back.ppm").read_bytes()
    assert len(set(left[15:])) > 5 and left == back, "2048 did not come back as it was left"
    # The cartridge's own save: this game adds one each time it is switched on, but not when it goes on.
    n = "Forest Walk (Demo).gb"
    srm = c.dir / f"Saves/{n}.srm"
    c.run("wait 5\n" + goto(n) + "press A\nwait 200\npress MENU\nwait 5"); first = srm.read_bytes()[0]
    c.run("wait 5\npress A\nwait 200\npress MENU\nwait 5")
    assert srm.read_bytes()[0] == first and "going on" in c.log
    return c

def start_over():
    """The grown-ups' menu forgets where a game was left, after asking, and nothing else."""
    c = Card("over")
    n = "Forest Walk (Demo).gb"
    menu = PARENT + "press DOWN\n" * 8 + "shot menu.ppm\npress A\nwait 3\n"
    c.run(menu + "shot none.ppm\npress A\npress DOWN\npress B\nwait 3\npress B\nwait 5")          # nothing to choose from
    c.run("wait 5\n" + goto(n) + "press A\nwait 200\npress MENU\nwait 5\npress RIGHT\npress A\nwait 60\npress MENU\nwait 5")
    srm, before = c.dir / f"Saves/{n}.srm", c.saves()
    first = srm.read_bytes()[0]
    assert f"{n}.state" in before and "builtin~2048.state" in before, before
    (c.dir / f"Saves/{n}.disc").write_text("2\n")
    (c.dir / f"Saves/{n}.state.old").write_bytes(b"x")          # as after a power cut: must not come back
    # Asked, but not sure: B, another game, or leaving. Then the second in the list, for real.
    c.run(menu + "shot list.ppm\npress A\nwait 3\nshot sure.ppm\npress B\nwait 3\npress A\npress DOWN\npress UP\npress A\npress MENU\nwait 3\npress B\nwait 5")
    assert f"{n}.state" in c.saves() and "builtin~2048.state" in c.saves(), "gone without a yes"
    at = "press DOWN\n" * (c.dir / "Saves/recent.txt").read_text().splitlines().index(n)
    c.run(menu + at + "press A\npress A\nwait 3\nshot done.ppm\npress A\npress A\npress B\nwait 3\npress B\nwait 3")
    s = c.saves()
    assert not [x for x in s if x.startswith(n) and x != f"{n}.srm"], s
    assert "builtin~2048.state" in s and srm.read_bytes()[0] == first, "touched something else"
    c.run("wait 5\n" + at.replace("DOWN", "RIGHT") + "press A\nwait 200\npress MENU\nwait 5")
    assert "going on" not in c.log and srm.read_bytes()[0] == first + 1, f"was not just switched on\n{c.log}"
    # 2048 keeps the board in its own save, so that has to go as well
    c = Card("over 2048", roms=False)
    c.run("wait 5\npress A\nwait 60\nshot title.ppm\npress START\nwait 30\n" + "press LEFT\nwait 20\npress DOWN\nwait 20\n" * 4 + "wait 60\nshot left.ppm\npress MENU\nwait 5")
    c.run(menu + "shot list.ppm\npress A\nwait 3\nshot sure.ppm\npress A\nwait 3\nshot done.ppm\npress B\nwait 3\npress B\nwait 3\npress A\nwait 60\nshot again.ppm\npress MENU\nwait 3")
    title, left, again = ((c.dir / f"{n}.ppm").read_bytes() for n in ("title", "left", "again"))
    assert title != left and again == title, "2048 did not start over"
    return c

def pulled_battery():
    """Even with no goodbye at all, at most half a minute of play is lost."""
    c = Card("pulled")
    c.run("wait 5\npress A\nwait 60\npress START\nwait 2200")     # the script just ends, mid-game
    assert "builtin~2048.state" in c.saves(), c.saves()
    return c

def daily_limit():
    c = Card("daily", ini="pin=5555\nminutes_per_day=15\n")
    (c.dir / "Saves").mkdir()
    (c.dir / "Saves/state.txt").write_text("day 20261231 used 850 bonus 0 pass 0 volume 50 seen 0\n")
    c.run("wait 5\nshot shelf.ppm\npress A\nwait 600\nshot countdown.ppm\nwait 2700\nshot over.ppm\n"
          "press B\nwait 3\npress A\nwait 60\nshot still.ppm\n" + PARENT + "press DOWN\nshot menu.ppm\npress A\nwait 3\npress B\nwait 5\n"
          "press A\nwait 120\nshot again.ppm\npress MENU\nwait 5")
    s = c.state()
    assert 900 <= s["used"] <= 910 and s["bonus"] >= 900, s
    assert c.pixel("over.ppm", 320, 200) == c.pixel("still.ppm", 320, 200)
    assert c.pixel("again.ppm", 30, 240) != c.pixel("over.ppm", 30, 240)
    # next morning there is time again
    c.run("wait 5\npress A\nwait 120\npress MENU\nwait 5", now=NOON + 86400)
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

GLOVES_OFF = PARENT + "press A\nwait 70\n"       # the first in the menu, and the glove coming off

def gloves_off():
    """A grown-up gets every game, no limits and saves of their own. The kids' things stay as they were."""
    n = "Forest Walk (Demo).gb"
    c = Card("off", ini=f"pin=5555\nminutes_per_day=15\nbedtime=11:00\nwake_up=13:00\nloudest_volume=50\nhide={n}\n")     # it is noon
    kids, own = c.dir / "Saves", c.dir / "Saves/Gloves off"
    kids.mkdir()
    (kids / "state.txt").write_text("day 20261231 used 900 bonus 0 pass 0 volume 30 seen 0\n")
    (kids / "recent.txt").write_text("builtin/2048\n")
    for e in "state", "srm", "disc": (kids / f"{n}.{e}").write_bytes(b"kids")
    before = {p.name: p.read_bytes() for p in kids.iterdir()}
    same = lambda: {k: v for k, v in before.items() if k != "state.txt" and (kids / k).read_bytes() != v}
    at = "press DOWN\n" * sorted(SHELF, key=lambda s: "The Ocean" if s == "Ocean, The.sfc" else s).index(n)
    c.run("wait 5\nshot kids.ppm\n" + GLOVES_OFF + "shot list.ppm\n" + at + "wait 20\nshot chosen.ppm\npress X\npress VOLUP\npress A\nwait 2500\nshot game.ppm\npress MENU\nwait 20\nshot after.ppm\n"
          "press L1\nwait 20\nshot favorites.ppm\npress START\nwait 3\nshot options.ppm\npress A\nwait 20\nshot back.ppm\npress A\nwait 30\nshot refused.ppm")
    assert 60 < min(c.pixel("list.ppm", 5, 470)) and max(c.pixel("list.ppm", 5, 470)) < 190, "not the grown-ups' screen"
    assert (own / "favorites.txt").read_text().splitlines() == [n] and not (own / "recent.txt").exists(), c.log
    assert not same(), f"the kids' saves changed: {same()}"
    used = lambda d: dict(zip(*[iter((d / "state.txt").read_text().split())] * 2))
    assert used(kids)["used"] == "900" and used(kids)["volume"] == "30" and used(own)["volume"] == "70", (used(kids), used(own))
    assert f"hide={n}" in (c.dir / "settings.ini").read_text()
    assert c.pixel("back.ppm", 5, 470) == c.pixel("kids.ppm", 5, 470) and max(c.pixel("refused.ppm", 320, 440)) < 250
    if os.path.exists(f"{CORES}/gambatte_libretro.so"):
        assert (own / f"{n}.state").exists() and (own / f"{n}.srm").exists(), c.log
        first = (own / f"{n}.srm").read_bytes()[0]
        # switched off in between: the kids come first again, and the grown-up goes on from the favorites
        c.run("wait 5\nshot start.ppm\n" + GLOVES_OFF + "press A\nwait 200\npress MENU\nwait 5\npress POWER\nwait 20\npress POWER\nwait 5\n"
              "press START\npress UP\npress A\nwait 200\nshot never.ppm")
        assert c.pixel("start.ppm", 5, 470) == c.pixel("kids.ppm", 5, 470), "still gloves off after switching on"
        assert "going on where it was left" in c.log and (own / f"{n}.srm").read_bytes()[0] == first, c.log
        assert not (c.dir / "never.ppm").exists(), "did not turn off"
        # starting over forgets only the grown-up's
        c.run(GLOVES_OFF + "press START\npress DOWN\npress DOWN\npress A\nwait 3\nshot over.ppm\npress A\npress A\npress B\npress B\nwait 5")
        assert not (own / f"{n}.state").exists() and not same(), same()
    return c

def glove_comes_off():
    """The mitten is pulled off in less than a second, and a button skips it."""
    c = Card("glove", roms=False)
    menu = PARENT + "shot menu.ppm\npress A\n"
    c.run(menu + "wait 12\nshot up.ppm\nwait 14\nshot off.ppm\nwait 8\nshot bare.ppm\nwait 30\nshot list.ppm\nwait 60\nshot later.ppm")
    assert near(c.pixel("up.ppm", 320, 170), (0xef, 0x53, 0x50)) and c.pixel("up.ppm", 5, 470) == c.pixel("menu.ppm", 5, 470), "no mitten over the menu"
    assert near(c.pixel("bare.ppm", 320, 290), (0xf6, 0xe9, 0xdc)), f"no hand: {c.pixel('bare.ppm', 320, 290)}"
    assert (c.dir / "list.ppm").read_bytes() == (c.dir / "later.ppm").read_bytes(), "still moving"
    n, ms = (int(c.log.split("glove off: ")[1].split()[i]) for i in (0, 3))
    assert n > 20 and ms <= 1000, (n, ms)
    c.run(menu + "wait 5\npress B\nwait 12\nshot skipped.ppm")
    assert (c.dir / "skipped.ppm").read_bytes() == (c.dir / "list.ppm").read_bytes(), "a button does not skip it"
    return c

def gloves_off_find():
    """Consoles on L1 and R1, and search."""
    c = Card("off find", roms=False)
    g = c.dir / "Games"; g.mkdir()
    for i in range(30): (g / f"Game {i:02}.nes").write_bytes(b"x")
    for n in ("Pokémon - Red.gb", "Other.gb"): (g / n).write_bytes(b"x")
    file = c.dir / "Saves/Gloves off/favorites.txt"
    def chosen(script):                                 # makes it a favorite to find out which one it is
        file.unlink(missing_ok=True)
        c.run(GLOVES_OFF + script + "press X\nwait 50")
        return file.read_text().strip() if file.exists() else None
    assert chosen("") == "builtin/2048", "does not start with all games"
    assert chosen("press R1\nwait 20\nshot gb.ppm\n") == "Other.gb", "no Game Boy tab"
    assert chosen("press R1\npress R1\npress RIGHT\n") == "Game 12.nes", "right is not a page down"
    assert chosen("hold DOWN 500\nwait 20\nshot end.ppm\n") == "Pokémon - Red.gb"
    assert chosen("press L1\nwait 20\nshot none.ppm\n") is None, "there are no favorites yet"
    pok = "press LEFT\npress A\npress LEFT\npress A\npress DOWN\npress LEFT\npress A\nwait 2\nshot type.ppm\npress START\nwait 20\n"
    assert chosen("press L1\npress Y\n" + pok + "shot found.ppm\n") == "Pokémon - Red.gb"
    assert chosen("press Y\n" + pok + "press B\n") == "builtin/2048", "B does not clear the search"
    return c

def favorites():
    """X makes a game a favorite. They have the first tab, in name order, and stay until X is pressed again."""
    c = Card("favorites", roms=False, ini="pin=5555\nhide=C.nes\n")
    g = c.dir / "Games"; g.mkdir()
    for n in "ABCD": (g / f"{n}.nes").write_bytes(b"x")
    file = c.dir / "Saves/Gloves off/favorites.txt"
    now = lambda: file.read_text().splitlines()
    c.run(GLOVES_OFF + "shot none.ppm\n" + "press DOWN\n" * 3 + "press X\npress UP\npress UP\npress X\nwait 20\nshot stars.ppm\n"
          "press L1\nwait 20\nshot two.ppm\nwait 50")
    assert now() == ["C.nes", "A.nes"], c.log           # one of them hidden from the kids
    with file.open("a") as f: f.write("On the second card.nes\n")
    c.run(GLOVES_OFF + "wait 20\nshot again.ppm\npress X\nwait 50\nshot one.ppm")      # starts with them, at A
    assert (c.dir / "again.ppm").read_bytes() == (c.dir / "two.ppm").read_bytes(), "not the favorites first"
    assert now() == ["C.nes", "On the second card.nes"], now()
    c.run(GLOVES_OFF + "press X\nwait 20\nshot empty.ppm\npress X\npress A\npress R1\nwait 20\nshot all.ppm\nwait 50")
    assert now() == ["On the second card.nes"], "forgot one that is not here now"
    assert (c.dir / "all.ppm").read_bytes() == (c.dir / "none.ppm").read_bytes(), "stars left over"
    return c

def wrong_pin():
    c = Card("pin")
    c.run("hold START+SELECT 70\nwait 5\npress LEFT\n" + "press A\n" * 4 + "wait 3\nshot wrong.ppm\npress B\nwait 5\nshot shelf.ppm")
    assert (c.dir / "settings.ini").read_text() == "pin=5555\n"
    c.run("wait 5\npress START\nwait 60")               # one finger early on START + SELECT
    assert not (c.dir / "Saves/recent.txt").exists(), "START alone started a game"
    return c

def parent_settings():
    c = Card("parent")
    c.run(PARENT + "press DOWN\npress DOWN\npress RIGHT\npress RIGHT\n"            # 30 minutes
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

def all_games():
    """X takes every game off the shelf, and puts them all back when none is left."""
    c = Card("all")
    menu = PARENT + "press DOWN\n" * 7 + "press A\nwait 3\n"
    hidden = lambda: (c.dir / "settings.ini").read_text().count("hide=")
    c.run(menu + "press DOWN\npress A\npress X\nwait 2\nshot none.ppm\npress B\nwait 2\npress B\nwait 5\nshot empty.ppm\n"
          "press DOWN\npress RIGHT\npress R1\npress A\nwait 30")       # nothing to start
    assert hidden() == len(SHELF), "some games are still on the shelf"
    assert not (c.dir / "Saves/recent.txt").exists(), "a hidden game started"
    c.run(menu + "press A\npress B\nwait 2\npress B\nwait 5\npress A\nwait 60")       # all off, then one back on
    assert hidden() == len(SHELF) - 1 and (c.dir / "Saves/recent.txt").exists(), "could not put one game back"
    c.run(menu + "press X\npress X\nwait 2\nshot all.ppm\npress B\nwait 2\npress B\nwait 5")
    assert hidden() == 0, "some games are still hidden"
    return c

def find_games():
    """The list of games: pages, holding down, and finding by name, console and what is on the shelf."""
    c = Card("find", roms=False)
    g = c.dir / "Games"; g.mkdir()
    for i in range(30): (g / f"Game {i:02}.nes").write_bytes(b"x")
    for n in ("Pokémon - Red.gb", "Other.gb"): (g / n).write_bytes(b"x")
    ini = c.dir / "settings.ini"
    order = ["builtin/2048"] + [f"Game {i:02}.nes" for i in range(30)] + ["Other.gb", "Pokémon - Red.gb"]
    menu, leave = PARENT + "press DOWN\n" * 7 + "press A\nwait 3\n", "\npress B\nwait 2\npress B\nwait 5"
    def hidden(script, before=()):
        ini.write_text("pin=5555\n" + "".join(f"hide={n}\n" for n in before))
        c.run(menu + script + leave)
        return sorted(l[5:] for l in ini.read_text().splitlines() if l.startswith("hide="))
    assert hidden("press RIGHT\npress A") == [order[8]], "right is not a page down"
    assert hidden("press RIGHT\npress RIGHT\npress LEFT\npress A") == [order[8]], "left is not a page up"
    assert hidden("hold DOWN 400\npress A") == [order[-1]], "holding down does not go on to the end and stay there"
    got = hidden("hold DOWN 60\npress A")
    assert len(got) == 1 and order.index(got[0]) > 3, f"holding down does not scroll: {got}"
    # typing: from Q, "POK" is 9 right, 1 left; 2 left and 1 down is K
    pok = "press LEFT\npress A\npress LEFT\npress A\npress DOWN\npress LEFT\npress A\nwait 2\nshot type.ppm\npress START\n"
    assert hidden("press Y\npress A\n" + pok + "wait 2\nshot find.ppm\npress B\nwait 2\nshot found.ppm\npress X") == ["Pokémon - Red.gb"]
    game_boy = "press Y\npress DOWN\npress RIGHT\npress RIGHT\npress B\n"       # All, Built in, Game Boy
    assert hidden(game_boy + "press X") == ["Other.gb", "Pokémon - Red.gb"]
    assert hidden(game_boy + "press X\npress X") == []
    on_shelf = "press Y\npress DOWN\npress DOWN\npress RIGHT\npress B\n"
    assert hidden(on_shelf + "wait 2\nshot on.ppm\npress DOWN\npress A", order[:3]) == sorted(order[:3] + [order[4]])
    assert hidden(on_shelf + "wait 2\nshot nothing.ppm\npress A\npress X\npress DOWN\npress RIGHT", order) == sorted(order)
    assert hidden(on_shelf + "press Y\npress UP\npress A\npress B\npress UP\npress A", order[:1]) == [], "did not list all games again"
    return c

def png(path, color, w=40, h=30, top=None):
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    path.parent.mkdir(exist_ok=True)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                     c(b"IDAT", zlib.compress(b"".join(b"\0" + bytes(top if top and y < h // 5 else color) * w for y in range(h)))) + c(b"IEND", b""))

def pictures():
    """Next to the game with the same name, or anywhere in Games with the name on the shelf."""
    c = Card("pictures")
    g = c.dir / "Games"
    png(g / "Colour Hop.png", (0, 255, 0))
    png(g / "forest-walk.PNG", (0, 0, 255))
    png(g / "Covers/The Ocean (Europe).png", (255, 0, 0))
    png(g / "Ice.png", (255, 255, 255))                                # not "Ice Slide"
    png(g / "2048.png", (255, 0, 255))
    png(g / "Orange Orchard.png", (0, 200, 0), 100, 50, top=(255, 255, 255))      # a wide box
    png(g / "Pocket Party.png", (0, 200, 0), 50, 70, top=(255, 255, 255))         # a tall one
    (g / "Little_Red_Car (USA).png").write_bytes(b"not a picture")
    c.run("wait 5\nshot row0.ppm\n" + "".join(f"press DOWN\nwait 3\nshot row{r}.ppm\n" for r in (1, 2, 3)))
    def tile(i, x, y):                                                 # the row it is in was chosen
        row = i // 3
        return c.pixel(f"row{row}.ppm", 26 + i % 3 * 204 + x, 92 + row * 235 - max(0, min(row * 235 - 59, 514)) + y)
    for i, want in (0, (255, 0, 255)), (1, (0, 255, 0)), (2, (0, 0, 255)), (8, (255, 0, 0)):
        assert near(tile(i, 90, 126), want), f"{SHELF[i]}: {tile(i, 90, 126)}"
    assert not near(tile(3, 12, 126), (255, 255, 255)), "Ice.png is not for Ice Slide"
    assert not near(tile(4, 12, 126), (0, 0, 0)), "a broken picture hides the coloured tile"
    for i, top, end in (5, 22 + 6, 22 + 84), (6, 4, 130):
        assert near(tile(i, 90, top), (255, 255, 255)), f"the top of the cover of {SHELF[i]} is cut off"
        assert near(tile(i, 90, end), (0, 200, 0)), f"the cover of {SHELF[i]} is not where it should be"
    r, green, b = tile(5, 90, 125)
    assert r + 40 < green < 150, f"no soft background below a wide cover: {r, green, b}"
    return c

def console_marks():
    """A small mark in the corner of the cover says which console. 2048 has none."""
    c = Card("marks", roms=False)
    g = c.dir / "Games"
    for n in ("2048", "A Cat", "B Dog"): png(g / f"{n}.png", (255, 255, 0))
    for n in ("A Cat.nes", "B Dog.sfc"): (g / n).write_bytes(b"x")
    c.run("wait 5\nshot marks.ppm\n" + PARENT + "press DOWN\n" * 7 + "press A\nwait 3\nshot list.ppm")
    def dark(i):                                                       # how wide the mark is, along its lower edge
        return sum(sum(c.pixel("marks.ppm", 26 + i * 204 + x, 92 + 135 - 10)) < 300 for x in range(180))
    assert dark(0) == 0 and 15 < dark(1) < dark(2) < 80, [dark(i) for i in range(3)]
    def ink(i):                                                        # the console's name in the list
        return sum(sum(c.pixel("list.ppm", x, y)) < 500 for y in range(91 + i * 43, 115 + i * 43) for x in range(308, 458))
    assert 0 < ink(1) < ink(2), "no consoles in the grown-ups' list"
    return c

def photos():
    """A game without a picture is played unseen for ten seconds, and leaves nothing behind but the picture."""
    if not os.path.exists(f"{CORES}/fceumm_libretro.so"): return Card("photos", roms=False)
    c = Card("photos", roms=False)
    g = c.dir / "Games"
    png(g / "A Cat.png", (0, 0, 255), 50, 70)
    nes = make_roms.nes()
    for n in ("A Cat.nes", "B Dog.nes"): (g / n).write_bytes(nes)
    (g / "C Noise.nes").write_bytes(b"x")
    red, blue = (190, 40, 20), (0, 0, 255)
    at = lambda shot, i: c.pixel(shot, 26 + i * 204 + 90, 92 + 40)
    # begun, but someone wants to play: that game has to come first, and the other gets its turn later
    c.run("wait 5\npress RIGHT\nwait 150\npress A\nwait 60\npress MENU\nwait 3\nshot played.ppm")
    assert "took its picture" not in c.log and (c.dir / "Saves/recent.txt").read_text() == "A Cat.nes\n", c.log
    shutil.rmtree(c.dir / "Saves")
    (c.dir / "Saves").mkdir()
    (c.dir / "Saves/B Dog.nes.pic").write_bytes(b"\0" * 320 * 240 * 2)     # an older version's, of where it was left: doesn't count
    c.run("wait 5\nshot before.ppm\nwait 100\nbackground\nwait 3\nshot after.ppm\nwait 100\nbackground")
    assert not near(at("before.ppm", 2), red) and near(at("after.ppm", 2), red), f"no picture: {at('after.ppm', 2)}\n{c.log}"
    assert near(at("after.ppm", 1), blue), "the cover was replaced"
    assert c.log.count("took its picture") == 1 and int(c.log.split("picture after ")[1].split()[0]) >= 9900, c.log
    assert c.log.count("C Noise.nes: the emulator said no") == 1, "a broken game is tried over and over"
    assert c.saves() == ["A Cat.nes.tile", "B Dog.nes.photo"], c.saves()
    kept = (c.dir / "Saves/B Dog.nes.photo").read_bytes()
    c.run("wait 5\nshot again.ppm\nwait 100\nbackground\npress RIGHT\npress RIGHT\npress A\nwait 60\npress MENU\nwait 3")
    assert near(at("again.ppm", 2), red) and "took its picture" not in c.log, "taken twice"
    assert "B Dog.nes.state" in c.saves() and (c.dir / "Saves/B Dog.nes.photo").read_bytes() == kept, "playing changed the picture"
    return c

def photo_of_title():
    """A game that starts to move by itself: the picture is the title from before."""
    if not os.path.exists(f"{CORES}/fceumm_libretro.so"): return Card("title", roms=False)
    c = Card("title", roms=False)
    (c.dir / "Games").mkdir()
    (c.dir / "Games/Demo.nes").write_bytes(make_roms.nes_demo())
    c.run("wait 100\nbackground\nwait 3\nshot title.ppm")
    d = (c.dir / "Saves/Demo.nes.photo").read_bytes()
    px = [(v >> 8 & 0xf8, v >> 3 & 0xfc, v << 3 & 0xf8) for v in struct.unpack(f"<{len(d) // 2}H", d)]
    red, white = sum(near(p, (190, 40, 20)) for p in px), sum(min(p) > 200 for p in px)
    assert red > len(px) // 3 and white > len(px) // 3, f"not the title: {red} red, {white} white of {len(px)}\n{c.log}"
    assert 7000 < int(c.log.split(", from ")[1].split()[0]) < 9000, c.log
    return c

def any_folder():
    """Games are found wherever they are on either card, but not among the saves, BIOS files or notes."""
    c = Card("folders", roms=False)
    c.second = c.dir / ".two"
    def put(card, name, data=b"x" * 300):
        (card / name).parent.mkdir(parents=True, exist_ok=True); (card / name).write_bytes(data)
    deep = "/".join("abcdefghij")
    for n in ("Top.nes", "GBA/Hop.gba", f"{deep}/Deep.gb", "Atari 2600/Rocks.bin", "Stuff/Junk.bin", "Games/NES/Same.nes", "NES/Same.nes",
              "Kids/Saves/Inner.nes", "Saves/Old.nes", "bios/Own.nes", "Logs/L.nes", "$RECYCLE.BIN/Gone.nes", ".Trashes/Gone.nes"): put(c.dir, n)
    put(c.dir, "README.md", b"# Notes about my games\n" * 20)
    put(c.dir, "Sega/Sunny.md", make_roms.md())
    make_roms.disc_into(c.dir / "Discs", "Trip 1", make_roms.playstation(), 2)
    put(c.dir, "Discs/Trip.m3u", b"Trip 1.cue\n")
    for n in ("ROMS/SNES/Ocean.sfc", "Other.nes", "Games/Third.nes", "nes/same.nes", "Saves/Old2.nes"): put(c.second, n)
    long = "/".join(["Quite a long name for a folder"] * 7) + "/A Long Way Down.nes"          # its saves need a shorter name
    put(c.dir, long, make_roms.nes())
    png(c.dir / "A Top.png", (0, 0, 255)); (c.dir / "A Top.nes").write_bytes(b"x")
    png(c.second / "Covers/Deep.png", (0, 255, 0))
    c.run("wait 5\nshot shelf.ppm\n", KG_LIST="1")
    got = sorted(l.split("\t")[1] for l in c.log.splitlines() if l.startswith("game\t"))
    want = sorted(["builtin/2048", "A Top.nes", "Top.nes", "GBA/Hop.gba", f"{deep}/Deep.gb", "Atari 2600/Rocks.bin", "NES/Same.nes", "Kids/Saves/Inner.nes",
                   "Sega/Sunny.md", "Discs/Trip.m3u", "ROMS/SNES/Ocean.sfc", "Other.nes", "Third.nes", long])
    assert got == want, f"missing {set(want) - set(got)}, too many {set(got) - set(want)}\n{c.log}"
    # on the shelf: 2048, A Long Way Down, A Top, Deep
    assert near(c.pixel("shelf.ppm", 26 + 2 * 204 + 90, 92 + 60), (0, 0, 255)), "no cover for a game next to it"
    assert near(c.pixel("shelf.ppm", 26 + 90, 92 + 235 + 60), (0, 255, 0)), "no cover from the other card"
    c.run("wait 5\npress RIGHT\npress A\nwait 60\npress MENU\nwait 3")
    assert (c.dir / "Saves/recent.txt").read_text().startswith(long), c.log
    if os.path.exists(f"{CORES}/fceumm_libretro.so"):
        s = [n for n in c.saves() if n.startswith("Quite")]
        assert any(n.endswith(".state") for n in s) and max(map(len, s)) <= 250, f"{s}\n{c.log}"
    return c

def second_card():
    """More games on a card that is only read. Saves, settings and what is hidden stay on the first."""
    c = Card("two", roms=False)
    c.second = c.dir / ".two"
    g, g2 = c.dir / "Games", c.second / "Games"
    g.mkdir()
    png(g / "Covers/B Dog.png", (0, 0, 255))                           # a picture may be on the other card
    (g2 / "Sub").mkdir(parents=True)
    (g / "A Cat.nes").write_bytes(b"x")
    for n in ("a cat.nes", "B Dog.nes"): (g2 / n).write_bytes(b"y")
    (g2 / "Sub/Hop.gbc").write_bytes(make_roms.gb(True))
    png(g2 / "Sub/Hop.png", (0, 255, 0))
    make_roms.disc_into(g2, "Trip 1", make_roms.playstation(), 2)
    (g2 / "Trip.m3u").write_text("Trip 1.cue\n")
    (c.dir / "settings.ini").write_text("pin=5555\nhide=Sub/Hop.gbc\nhide=B Dog.nes\n")
    before = {p: p.read_bytes() for p in c.second.rglob("*") if p.is_file()}
    games = lambda: sorted(l.split("\t")[1] for l in c.log.splitlines() if l.startswith("game\t"))
    for d in (c.second, g2, g2 / "Sub"): d.chmod(0o555)
    try:
        # 2048, A Cat and Trip are on the shelf; the first in the grown-ups' list is hidden and shown again, which saves
        change = PARENT + "press DOWN\n" * 7 + "press A\nwait 3\npress A\npress A\nwait 2\npress B\nwait 2\npress B\nwait 5\n"
        c.run("wait 5\n" + change, KG_LIST="1")
        assert games() == ["A Cat.nes", "B Dog.nes", "Sub/Hop.gbc", "Trip.m3u", "builtin/2048"], games()
        two, c.second = c.second, c.dir / ".nothing here"               # taken out, and a setting changed
        c.run("wait 5\n" + change, KG_LIST="1")
        assert games() == ["A Cat.nes", "builtin/2048"], games()
        ini = (c.dir / "settings.ini").read_text()
        assert ini.count("hide=Sub/Hop.gbc") == 1 and ini.count("hide=B Dog.nes") == 1 and ini.count("hide=") == 2, ini
        c.second = two
        (c.dir / "settings.ini").write_text("pin=5555\nhide=A Cat.nes\nhide=Trip.m3u\n")
        c.run("wait 5\nshot shelf.ppm")
        for i, want in (1, (0, 0, 255)), (2, (0, 255, 0)):
            got = c.pixel("shelf.ppm", 26 + i * 204 + 90, 92 + 60)
            assert near(got, want), f"cover {i}: {got}"
        c.run("wait 5\npress RIGHT\npress RIGHT\npress A\nwait 100\nshot game.ppm\npress MENU\nwait 3")
        assert (c.dir / "Saves/recent.txt").read_text() == "Sub/Hop.gbc\n"
        if os.path.exists(f"{CORES}/gambatte_libretro.so"):
            assert near(c.pixel("game.ppm"), (0, 255, 0)) and "Sub~Hop.gbc.state" in c.saves(), f"{c.saves()}\n{c.log}"
        assert before == {p: p.read_bytes() for p in two.rglob("*") if p.is_file()}, "the second card was written to"
    finally:
        for d in (c.dir / ".two", g2, g2 / "Sub"): d.chmod(0o755)
    return c

def usb_copy():
    """A computer gets the second card, and what it put there is on the shelf afterwards, without switching off."""
    c = Card("usb", roms=False)
    c.second = c.dir / ".two"
    (c.dir / "Games").mkdir(); c.second.mkdir()
    (c.second / "Old.nes").write_bytes(b"x")
    (c.dir / "settings.ini").write_text("pin=5555\nhide=Old.nes\n")
    new = c.dir / ".new"
    def copied(): new.mkdir(); (new / "New.nes").write_bytes(b"y"); png(new / "New.png", (0, 255, 0))
    env = dict(KG_USB_FROM=str(new), KG_USB_TO=str(c.second / "New"))
    menu = PARENT + "press DOWN\n" * 9
    tile = lambda shot, i: c.pixel(shot, 26 + i * 204 + 90, 92 + 60)
    # Old is put back on the shelf first: the new search must not hide it again. Then plugged in, copied, ejected.
    copied()
    c.run("wait 5\n" + PARENT + "press DOWN\n" * 7 + "press A\nwait 3\npress DOWN\npress A\npress B\nwait 2\npress DOWN\npress DOWN\nshot menu.ppm\n"
          "press A\nwait 5\nshot plug.ppm\nusb connected\nwait 40000\nshot connected.ppm\nusb ejected\nwait 5\nshot back.ppm\npress B\nwait 5\nshot shelf.ppm", **env)
    assert c.log.count("usb: shared") == c.log.count("usb: stopped") == 1, c.log
    assert "hide=" not in (c.dir / "settings.ini").read_text()
    assert near(tile("shelf.ppm", 1), (0, 255, 0)), "the new game is not on the shelf"
    assert tile("shelf.ppm", 2) != c.pixel("shelf.ppm", 10, 470) and c.pixel("back.ppm", 30, 330) == c.pixel("menu.ppm", 30, 330), "not back in the menu"
    # B while it is connected asks first. B again goes on, A stops.
    c.run(menu + "press A\nusb connected\nwait 5\npress B\nwait 5\nshot sure.ppm\npress B\nwait 5\nshot on.ppm")
    assert "usb: stopped" not in c.log and (c.dir / "sure.ppm").read_bytes() != (c.dir / "on.ppm").read_bytes()
    assert (c.dir / "on.ppm").read_bytes() == (c.dir / "connected.ppm").read_bytes()
    c.run(menu + "press A\nusb connected\nwait 5\npress B\nwait 5\npress A\nwait 5", KG_USB_UNREADABLE="1")
    assert "usb: stopped" in c.log
    # Nothing plugged in: B stops at once, and so does the time
    c.run(menu + "press A\nwait 5\npress B\nwait 5"); assert "usb: stopped" in c.log
    c.run(menu + "press A\nwait 37000"); assert "usb: stopped" in c.log
    # An empty battery gives the card back before switching off
    assert c.run(menu + "press A\nwait 5\nbattery 2\nwait 400") == 0 and "usb: stopped" in c.log
    c.run(menu + "usb none\npress A\nwait 5\nshot none.ppm\npress B\nwait 5"); assert "usb: shared" not in c.log
    return c

def usb_update():
    """A computer gets the system, with or without a second card, and the handheld turns off to start the new one."""
    c = Card("update", roms=False)
    menu = PARENT + "press DOWN\n" * 10 + "usb none\nshot menu.ppm\npress A\nwait 5\n"
    off = c.run(menu + "shot plug.ppm\nusb connected\nwait 300\nshot connected.ppm\nusb ejected\nwait 5\nshot done.ppm\npress A\nwait 400\nshot never.ppm")
    assert off == 0 and not (c.dir / "never.ppm").exists(), c.log
    assert c.log.count("usb: system shared") == c.log.count("usb: stopped") == 1 and "usb: shared" not in c.log, c.log
    # B at the end goes back to the menu
    c.run(menu + "usb connected\nwait 5\nusb ejected\nwait 5\npress B\nwait 5\nshot back.ppm")
    assert c.pixel("back.ppm", 30, 330) == c.pixel("menu.ppm", 30, 330)
    # Stopped before it was ejected: asks first, and doesn't talk of a new version
    c.run(menu + "usb connected\nwait 5\npress B\nwait 5\npress A\nwait 5\nshot back.ppm")
    assert "usb: stopped" in c.log and c.pixel("back.ppm", 30, 330) == c.pixel("menu.ppm", 30, 330)
    return c

def long_names():
    c = Card("names", roms=False)
    g = c.dir / "Games"; g.mkdir()
    for n in ("A Cat", "B The Adventures of the Tiny Whale", "C" * 40): (g / f"{n}.nes").write_bytes(b"x")
    c.run("wait 5\npress RIGHT\npress RIGHT\nwait 3\nshot names.ppm")
    def ink(i, line):                                                  # how much text is below tile i
        y = 92 + 135 + 13 + line * 21
        return sum(sum(c.pixel("names.ppm", x, yy)) < 400 for yy in range(y + 5, y + 21) for x in range(18 + i * 204, 214 + i * 204))
    assert ink(1, 0) and not ink(1, 1), "a short name takes one line"
    assert ink(2, 0) > 200 and ink(2, 1) > 200, "a long name does not go on in a second line"
    return c

def broken_games():
    c = Card("broken", roms=False)
    g = c.dir / "Games"; g.mkdir()
    (g / "Bad Zip.zip").write_bytes(b"PK\x03\x04" + b"\xff" * 400)
    z = c.dir / ".ok"; make_roms_into(z)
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
    c.run("wait 5\n" + goto(n) + "press A\nwait 250\nshot game.ppm\npress MENU\nwait 3")
    assert f"{n}.state.bad" in c.saves() and f"{n}.loading" not in c.saves(), c.saves()
    return c

def interrupted_save():
    """Whatever step of saving a power cut hits, a complete copy is found again."""
    c = Card("cut")
    s = c.dir / "Saves"; s.mkdir()
    for name, files in {"a": {"": b"good", ".new": b"par"}, "b": {".new": b"good", ".old": b"prev"},
                        "c": {"": b"", ".old": b"good"}, "d": {"": b"good", ".old": b"prev"},
                        "e": {"": b"", ".new": b"", ".old": b"good"}, "f": {"": b"", ".new": b"good"}}.items():
        for ext, data in files.items(): (s / f"{name}.srm{ext}").write_bytes(data)
    (c.dir / "settings.ini").rename(c.dir / "settings.ini.old")
    c.run("wait 5")
    for n in "abcdef": assert (s / f"{n}.srm").read_bytes() == b"good", n
    assert not [p for p in c.saves() if p.endswith((".new", ".old"))], c.saves()
    assert "pin=5555" in (c.dir / "settings.ini").read_text()
    return c

def nap_and_power():
    c = Card("nap")
    r = c.run("wait 5\npress A\nwait 100\npress POWER\nwait 20\nshot dark.ppm\npress POWER\nwait 30\nshot awake.ppm\n"
              "press POWER\nwait 6000\nshot never.ppm")
    assert c.pixel("dark.ppm", 10, 10) == (0, 0, 0) and c.pixel("awake.ppm") != (0, 0, 0)
    assert r == 0 and not (c.dir / "never.ppm").exists(), "did not power off after a long nap"
    assert "builtin~2048.state" in c.saves()
    return c

def battery_on_shelf():
    c = Card("indicator")
    look = "wait 320\nshot "                         # the launcher looks every five seconds
    c.run(f"battery 80\n{look}full.ppm\nbattery 30\n{look}some.ppm\nbattery 10\n{look}low.ppm\ncharging 1\n{look}plugged.ppm\n"
          f"battery -1\n{look}unknown.ppm\ncharging 0\nbattery 80\n" + "press DOWN\n" * 3 + f"{look}down.ppm\nbattery 10\n{look}down_low.ppm")
    left, right, bolt = (578, 28), (598, 28), (591, 26)
    def is_(shot, at, what):
        r, g, b = c.pixel(shot, *at)
        assert {"green": g > r + 30, "red": r > g + 60, "white": min(r, g, b) > 245, "dark": max(r, g, b) < 110}[what], (shot, at, (r, g, b))
    is_("full.ppm", left, "green"); is_("full.ppm", right, "green")
    is_("some.ppm", left, "green"); is_("some.ppm", right, "white")
    is_("low.ppm", left, "red"); is_("low.ppm", right, "white")
    is_("plugged.ppm", left, "green"); is_("plugged.ppm", bolt, "dark")
    outline = (590, 17)                             # the dark edge of the battery
    assert min(c.pixel("unknown.ppm", *outline)) > 150, "a battery is shown though its charge is unknown"
    assert max(c.pixel("full.ppm", *outline)) < 110
    assert max(c.pixel("down.ppm", *outline)) >= 110, "the battery covers the games"
    is_("down_low.ppm", outline, "dark"); is_("down_low.ppm", left, "red")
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
    tests = [first_run, hello, kept_covers, saves_and_resume, start_over, pulled_battery, daily_limit, bedtime, gloves_off, glove_comes_off, gloves_off_find, favorites, wrong_pin, parent_settings, all_games, find_games, pictures, console_marks, photos, photo_of_title, any_folder, second_card, usb_copy, usb_update, long_names, broken_games, which_console, missing_bios, own_saves,
             crash_on_resume, interrupted_save, nap_and_power, battery_on_shelf, empty_battery]
    skipped = []
    for n, col in GAMES.items():
        core = CORE.get(n.rsplit(".", 1)[1], "genesis_plus_gx")
        if not col: continue
        (tests.append(one_game(n, col)) if os.path.exists(f"{CORES}/{core}_libretro.so") else skipped.append(f"{n} (no {core})"))
    for n, (_, _, core, _) in MORE.items():
        (tests.append(other_game(n)) if os.path.exists(f"{CORES}/{core}_libretro.so") else skipped.append(f"{n} (no {core})"))
    for n, (_, _, _, core, _) in DISCS.items():
        (tests.append(disc_game(n)) if os.path.exists(f"{CORES}/{core}_libretro.so") else skipped.append(f"{n} (no {core})"))
    if os.path.exists(f"{CORES}/pcsx_rearmed_libretro.so"): tests.append(second_disc)
    only = sys.argv[1:]                                 # names of tests, to run just those
    tests = [t for t in tests if not only or any(o in t.__name__ for o in only)]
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
