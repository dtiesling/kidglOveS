#!/usr/bin/env python3
"""The updater for a Mac and Windows: update_card.py with a window, and the images for all handhelds inside.
updater.spec makes the app. Without that, for trying it: app.py FOLDER_WITH_IMAGES

    app --by-itself LOG    presses the button as soon as there is a card, writes to LOG how that went, and closes
                           half a minute later. For tests/updater.py
"""
import queue, re, sys, threading, time, tkinter as tk
from pathlib import Path
from tkinter import ttk

import update_card

SKY, INK, SOFT, RED = "#e6f3fb", "#1f2f55", "#4d618a", "#ef5350"
MAC, WINDOWS = sys.platform == "darwin", sys.platform == "win32"
FONT = "Helvetica Neue" if MAC else "Segoe UI" if WINDOWS else "DejaVu Sans"
BIG, SMALL = (22, 14) if MAC else (17, 11)
EJECT = ("Click the eject symbol next to KGBOOT in Finder" if MAC else
         "In File Explorer, right-click KGBOOT and choose Eject" if WINDOWS else "Eject KGBOOT")

CONNECT = """By USB, with the card left in: on the handheld, hold START + SELECT and choose "Update by USB". \
Then connect it with a cable that carries data, not just power. A card with v0.1.1 can't do this yet.

Or turn the handheld off and put its card in this computer.""" + \
    ("\n\nIf your Mac asks whether kidglOveS Updater may use files on a removable volume, allow it." if MAC else
     "\n\nIf Windows offers to format a drive, say no." if WINDOWS else "")


def find_images():
    """{"RG35XX Pro": (version, path)}"""
    here = Path(getattr(sys, "_MEIPASS", sys.argv[1] if len(sys.argv) > 1 else "."))
    names = {"rg35xxpro": "RG35XX Pro", "r36s": "R36S"}
    found = {}
    for path in sorted(here.glob("kidgloves-*.img.gz")):
        m = re.fullmatch(r"kidgloves-(\w+?)-(v.+)\.img\.gz", path.name)
        if m and m[1] in names:
            found[names[m[1]]] = m[2], path
    return found


class App:
    def __init__(self, log=None):
        self.images, self.log = find_images(), log
        self.news = queue.Queue()                   # from the threads, which may not touch the window
        self.cards, self.state = [], "looking"      # then "busy", "done" and "gone", or "failed"
        self.root = root = tk.Tk()
        root.title("kidglOveS Updater")
        root.configure(bg=SKY)
        root.resizable(False, False)
        if not MAC:                                 # there it comes with the app
            icon = tk.PhotoImage(file=Path(__file__).with_name("icon.png"))
            root.iconphoto(True, icon.subsample(4), icon.subsample(32))
        root.protocol("WM_DELETE_WINDOW", self.close)
        box = tk.Frame(root, bg=SKY, padx=36, pady=28)
        box.pack()
        self.face = tk.Canvas(box, width=72, height=72, bg=SKY, highlightthickness=0)
        self.face.pack(anchor="w")
        label = lambda size, color, **a: tk.Label(box, bg=SKY, fg=color, font=(FONT, size, *a.pop("style", ())), justify="left", anchor="w", wraplength=460, **a)
        self.title = label(BIG, INK, style=("bold",))
        self.title.pack(fill="x", pady=(14, 8))
        self.text = label(SMALL, SOFT, height=11, width=1)
        self.text.configure(anchor="nw")
        self.text.pack(fill="x")
        room = tk.Frame(box, bg=SKY, width=460, height=24)      # for the bar, which is only there at times
        room.pack(pady=(4, 12))
        self.bar = ttk.Progressbar(room, mode="indeterminate")
        self.button = ttk.Button(box, command=self.press)
        self.button.pack(anchor="e")
        self.show()
        root.bind("<Return>", lambda e: self.press())
        threading.Thread(target=self.look, daemon=True).start()
        root.after(100, self.hear)

    # ---- in their own threads ----
    def look(self):
        while True:
            if self.state != "busy":
                found = [(c, update_card.handheld(lambda f: (c / f).is_file())) for c in update_card.find_cards()]
                self.news.put(("cards", [f for f in found if f[1]]))
            time.sleep(1)

    def work(self, image, card):
        try:
            update_card.update(image, card, lambda s: self.news.put(("step", s)))
            self.news.put(("done", ""))
        except update_card.Problem as e:
            self.news.put(("failed", str(e)))
        except Exception as e:                      # or the window would wait for ever
            self.news.put(("failed", f"Something unexpected went wrong: {e!r}\nUpdate again before you use the card."))

    # ---- the window ----
    def hear(self):
        while not self.news.empty():
            what, value = self.news.get()
            if what == "step":
                self.text.configure(text=f"{value}\n\nLeave everything connected. This takes a minute or two.")
                continue
            if what == "cards":
                if self.state == "busy": continue   # from before the button was pressed
                was, self.cards = self.cards, value
                if self.state == "done" and not value: self.state = "gone"
                elif value == was: continue
                elif self.state in ("gone", "failed") and value: self.state = "looking"      # another one, or once more
            else:
                self.state, self.why = what, value
                if self.log:
                    self.log.write_text(f"{what}\n{value}", encoding="utf-8")
                    self.root.after(30000, self.root.destroy)
            self.show()
            if self.log and self.ready() and not self.log.exists(): self.root.after(3000, self.press)
        self.root.after(100, self.hear)

    def ready(self):
        return self.state == "looking" and len(self.cards) == 1 and self.cards[0][1] in self.images

    def press(self):
        if self.state in ("done", "gone"):
            self.root.destroy()
        elif self.state == "failed":
            self.state = "looking"
            self.show()
        elif self.ready():
            (card, name), self.state = self.cards[0], "busy"
            self.show()
            threading.Thread(target=self.work, args=(self.images[name][1], card), daemon=True).start()

    def close(self):
        if self.state == "busy":
            self.title.configure(text="Not now, please")
            self.root.bell()
        else:
            self.root.destroy()

    def show(self):
        happy, button = True, "Update"
        if self.state == "busy":
            title, text = "Updating…", ""
        elif self.state == "done":
            title, button = "Almost done", "Close"
            text = f"The new version is on the card. {EJECT}, and KIDGLOVES too if it is there."
        elif self.state == "gone":
            title, button = "Done!", "Close"
            text = "Put the card back if you took it out. Turn the handheld off and on again to start the new version."
        elif self.state == "failed":
            title, text, happy, button = "That didn't work", self.why, False, "Back"
        elif not self.images:
            title, text, happy = "This updater is incomplete", "Please download it again.", False
        elif not self.cards:
            title, text = "Connect your handheld", CONNECT
        elif len(self.cards) > 1:
            title, text, happy = "More than one card", "Leave only the one to update connected:\n\n" + "\n".join(f"{c} ({n})" for c, n in self.cards), False
        elif not self.ready():
            title, text, happy = "No new version for this one", f"The card is for the {self.cards[0][1]}. This updater is for: {', '.join(self.images)}.", False
        else:
            card, name = self.cards[0]
            title = f"Found your {name}"
            text = f"Put kidglOveS {self.images[name][0]} on it?\n\nGames, saves and settings stay as they are. Only the system is replaced, on {card}."
        self.title.configure(text=title)
        self.text.configure(text=text)
        self.button.configure(text=button, state="normal" if self.ready() or self.state in ("done", "gone", "failed") else "disabled")
        if self.state == "busy":
            self.bar.place(relwidth=1, rely=0.5, anchor="w")
            self.bar.start(12)
        else:
            self.bar.stop()
            self.bar.place_forget()
        self.draw(happy)

    def draw(self, happy):
        f = self.face
        f.delete("all")
        f.create_oval(2, 2, 70, 70, fill=RED, outline=RED)
        for x in 23, 49:
            f.create_line(x, 28, x, 32, fill="white", width=8, capstyle="round")
        f.create_line(28, 46 if happy else 52, 36, 51 if happy else 47, 44, 46 if happy else 52, fill="white", width=4, smooth=True, capstyle="round")


if __name__ == "__main__":
    by_itself = sys.argv[1:2] == ["--by-itself"]
    App(Path(sys.argv[2]) if by_itself else None).root.mainloop()
