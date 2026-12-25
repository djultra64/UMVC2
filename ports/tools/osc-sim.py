#!/usr/bin/env python3
"""
MvC2 OSC endpoint simulator.

Sends the messages port/sdl/osc.c sends (OSC.md), one bundle a frame, from a made-up match of two teams of three
(vital and red vital, tags, assists, the hyper combo gauge and hyper combos, KOs, the clock), so a receiver
(TouchDesigner, Chataigne, an LED display) can be set up without the game, on any machine with Python 3.

Usage:
    python3 osc-sim.py                       # -> 127.0.0.1:9000, arcade mode, ~60 fps
    python3 osc-sim.py --host scoreboard-pc --port 9000
    python3 osc-sim.py --p1 Ryu,Cable,Sentinel --p2 Storm,Magneto,Psylocke
    python3 osc-sim.py --p1 0,23,52          # by character number
"""
import argparse
import random
import socket
import struct
import sys
import time

# character number -> name, as osc.c's pl_name[59]
PL_NAME = [
    "Ryu", "Zangief", "Guile", "Morrigan", "Anakaris", "Strider Hiryu", "Cyclops", "Wolverine", "Psylocke",
    "Iceman", "Rogue", "Captain America", "Spider-Man", "Hulk", "Venom", "Doctor Doom", "Tron Bonne", "Jill",
    "Hayato", "Ruby Heart", "SonSon", "Amingo", "Marrow", "Cable", "Abyss", "Abyss", "Abyss", "Chun-Li",
    "Mega Man", "Roll", "Akuma", "B.B. Hood", "Felicia", "Charlie", "Sakura", "Dan", "Cammy", "Dhalsim",
    "M. Bison", "Ken", "Gambit", "Juggernaut", "Storm", "Sabretooth", "Magneto", "Shuma-Gorath", "War Machine",
    "Silver Samurai", "Omega Red", "Spiral", "Colossus", "Iron Man", "Sentinel", "Blackheart", "Thanos", "Jin",
    "Captain Commando", "Wolverine (Bone Claw)", "Servbot",
]
PLAYABLE = [i for i in range(len(PL_NAME)) if not 24 <= i <= 26]    # not Abyss

VITAL_MAX = 144          # a character's full vital
GAUGE_MAX = 144          # a level of the hyper combo gauge, of 5
START_TIME = 99          # the clock, seconds


# ---- OSC encoding ----
def _pad(b):
    return b + b"\0" * (4 - (len(b) % 4))


def osc_msg(addr, tag, args):
    out = _pad(addr.encode("latin1")) + _pad(("," + tag * len(args)).encode("latin1"))
    for arg in args:
        if tag == "i":
            out += struct.pack(">i", int(arg))
        elif tag == "f":
            out += struct.pack(">f", float(arg))
        elif tag == "s":
            out += _pad(str(arg).encode("latin1"))
    return out


class Sender:
    """A frame's messages, sent as one bundle by send()."""
    def __init__(self, host, port):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.dst = (host, port)
        self.n = 0
        self.msgs = []

    def add(self, addr, tag, *args):
        m = osc_msg(addr, tag, args)
        self.msgs.append(struct.pack(">i", len(m)) + m)

    def send(self):
        # "#bundle", the time tag "immediately", then each message after its size
        self.sock.sendto(b"#bundle\0" + struct.pack(">II", 0, 1) + b"".join(self.msgs), self.dst)
        self.msgs = []
        self.n += 1


class Team:
    def __init__(self, chars, cpu):
        self.chars = chars
        self.cpu = cpu
        self.wins = 0
        self.reset()

    def reset(self):
        self.assist = [random.randint(0, 2) for _ in range(3)]
        self.vital = [float(VITAL_MAX)] * 3
        self.red = [float(VITAL_MAX)] * 3
        self.place = [0, 1, 2]      # each character's place: 0 on point
        self.called = [0.0] * 3     # seconds a partner called in stays
        self.gauge = float(GAUGE_MAX)   # a level to start with
        self.combo = 0
        self.combo_left = 0.0
        self.hyper = 0              # the hyper combos chained, while one runs
        self.team_hyper = 0
        self.hyper_left = 0.0

    def point(self):
        return self.place.index(0)

    def left(self):
        return sum(v > 0 for v in self.vital)

    def tag(self, to):
        """The character at place to (1 or 2) comes in; the one on point takes its place."""
        a, b = self.point(), self.place.index(to)
        self.place[a], self.place[b] = to, 0

    def hit(self, dmg):
        """The point character takes dmg, part of it as red vital; beaten, the next comes in."""
        p = self.point()
        self.vital[p] = max(0.0, self.vital[p] - dmg)
        self.red[p] = max(self.vital[p], self.red[p] - dmg * 0.75)
        if self.vital[p] <= 0:
            self.red[p] = 0.0
            for to in (1, 2):
                if self.vital[self.place.index(to)] > 0:
                    self.tag(to)
                    break

    def step(self, dt):
        p = self.point()
        for i in range(3):
            self.called[i] = max(0.0, self.called[i] - dt)
            if i != p and self.vital[i] > 0:    # a partner's red vital comes back while it waits
                self.vital[i] = min(self.red[i], self.vital[i] + 4 * dt)
        self.combo_left = max(0.0, self.combo_left - dt)
        if self.combo_left <= 0:
            self.combo = 0
        self.hyper_left = max(0.0, self.hyper_left - dt)
        if self.hyper_left <= 0:
            self.hyper = self.team_hyper = 0

    def send(self, tx, side):
        pre = f"/mvc2/p{side + 1}"
        p = self.point()
        on = [int(i == p or self.called[i] > 0 or (self.team_hyper and self.vital[i] > 0)) for i in range(3)]
        tx.add(pre + "/char", "i", *self.chars)
        tx.add(pre + "/name", "s", *(PL_NAME[c] for c in self.chars))
        tx.add(pre + "/health", "f", *(v / VITAL_MAX for v in self.vital))
        tx.add(pre + "/red", "f", *(v / VITAL_MAX for v in self.red))
        tx.add(pre + "/assist", "i", *self.assist)
        tx.add(pre + "/place", "i", *self.place)
        tx.add(pre + "/in", "i", *on)
        tx.add(pre + "/point", "i", p)
        tx.add(pre + "/gauge", "f", self.gauge / GAUGE_MAX)
        tx.add(pre + "/gauge/level", "i", int(self.gauge // GAUGE_MAX))
        tx.add(pre + "/combo", "i", self.combo)
        tx.add(pre + "/hyper", "i", self.hyper)
        tx.add(pre + "/hyper/team", "i", self.team_hyper)
        tx.add(pre + "/cpu", "i", self.cpu)
        tx.add(pre + "/wins", "i", self.wins)


def resolve_char(s):
    try:
        v = int(s)
        return v if 0 <= v < len(PL_NAME) else 0
    except ValueError:
        low = s.strip().lower()
        for i, n in enumerate(PL_NAME):
            if n.lower() == low:
                return i
        print(f"unknown character '{s}', using Ryu", file=sys.stderr)
        return 0


def resolve_team(s):
    if not s:
        return random.sample(PLAYABLE, 3)
    chars = [resolve_char(c) for c in s.split(",")][:3]
    return chars + random.sample([c for c in PLAYABLE if c not in chars], 3 - len(chars))


def team_text(t):
    return "/".join(f"{PL_NAME[c]} {v / VITAL_MAX:.0%}" for c, v in zip(t.chars, t.vital))


def main():
    ap = argparse.ArgumentParser(description="MvC2 OSC endpoint simulator")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=9000)
    ap.add_argument("--fps", type=float, default=60.0)
    ap.add_argument("--mode", default="arcade", choices=["arcade", "dc"])
    ap.add_argument("--p1", default="", help="three characters, by name or number, with commas")
    ap.add_argument("--p2", default="")
    ap.add_argument("--seed", type=int, default=None)
    args = ap.parse_args()

    if args.seed is not None:
        random.seed(args.seed)

    tx = Sender(args.host, args.port)
    teams = [Team(resolve_team(args.p1), cpu=0), Team(resolve_team(args.p2), cpu=1)]

    print(f"osc-sim -> {args.host}:{args.port}  mode={args.mode}  "
          f"{', '.join(PL_NAME[c] for c in teams[0].chars)} vs "
          f"{', '.join(PL_NAME[c] for c in teams[1].chars)}  {args.fps:g} fps")
    print("Ctrl-C to stop.")

    dt = 1.0 / args.fps
    frame = 0
    stage = random.randint(0, 7)
    time_left = float(START_TIME)
    state = 4             # the fight's step: 4 the fight, 5 on after it
    winner = -1
    result = -1           # 0 a KO, 1 both teams beaten, 2 a draw on time, 3 a win on time
    over_hold = 0.0       # seconds the end is held before the next fight
    next_sec = time.time()

    try:
        while True:
            now = time.time()
            if now < next_sec:
                time.sleep(min(dt, next_sec - now))
            next_sec += dt
            frame += 1

            if state == 4:
                # the fight: the clock runs, the point characters trade hits, the gauges fill
                time_left = max(0.0, time_left - dt)
                for atk, dfn in ((teams[0], teams[1]), (teams[1], teams[0])):
                    r = random.random()
                    if r < 3.0 * dt:                            # a hit
                        dmg = random.uniform(2, 7)
                        dfn.hit(dmg)
                        atk.combo += 1
                        atk.combo_left = 0.6
                        atk.gauge = min(5.0 * GAUGE_MAX, atk.gauge + dmg * 3)
                    elif r < 3.3 * dt and atk.left() > 1 and not atk.hyper:  # an assist, or a tag
                        to = random.choice((1, 2))
                        i = atk.place.index(to)
                        if atk.vital[i] > 0:
                            if random.random() < 0.7:
                                atk.called[i] = 1.2
                            else:
                                atk.tag(to)
                    elif r < 3.4 * dt and atk.gauge >= GAUGE_MAX and not atk.hyper:  # a hyper combo
                        team = atk.gauge >= 2 * GAUGE_MAX and atk.left() > 1 and random.random() < 0.3
                        atk.gauge -= GAUGE_MAX * (min(atk.left(), int(atk.gauge // GAUGE_MAX)) if team else 1)
                        atk.hyper, atk.team_hyper, atk.hyper_left = 1, int(team), 2.5
                        dfn.hit(random.uniform(25, 45) * (1.5 if team else 1))
                    elif r < 3.6 * dt and atk.hyper and not atk.team_hyper and atk.hyper < 3 \
                            and atk.gauge >= GAUGE_MAX and atk.left() > 1:   # a delayed hyper combo: the next one in
                        to = 1 if atk.vital[atk.place.index(1)] > 0 else 2
                        if atk.vital[atk.place.index(to)] > 0:
                            atk.tag(to)
                            atk.gauge -= GAUGE_MAX
                            atk.hyper += 1
                            atk.hyper_left = 2.5
                            dfn.hit(random.uniform(20, 35))
                for t in teams:
                    t.step(dt)

                # how it ends
                left = [t.left() for t in teams]
                if not left[0] or not left[1]:
                    state = 5
                    winner = -1 if left[0] == left[1] else 0 if left[0] else 1
                    result = 1 if winner < 0 else 0
                elif time_left <= 0.0:
                    state = 5
                    total = [sum(t.vital) for t in teams]
                    winner = -1 if abs(total[0] - total[1]) < 1 else 0 if total[0] > total[1] else 1
                    result = 2 if winner < 0 else 3
                if state == 5:
                    over_hold = 4.0
                    for i, t in enumerate(teams):
                        t.wins = t.wins + 1 if i == winner else 0
            else:
                over_hold -= dt
                if over_hold < 2.0:
                    state = 6                                   # the winner's pose
                if over_hold <= 0.0:
                    # the loser's side picks a new team
                    for i, t in enumerate(teams):
                        if i != winner:
                            t.chars = random.sample(PLAYABLE, 3)
                        t.reset()
                    stage = random.randint(0, 7)
                    time_left = float(START_TIME)
                    state, winner, result = 4, -1, -1

            # ---- what osc.c sends, in its order ----
            tx.add("/mvc2/frame", "i", frame)
            tx.add("/mvc2/mode", "s", args.mode)
            tx.add("/mvc2/scene", "s", "fight")
            tx.add("/mvc2/active", "i", 1)
            teams[0].send(tx, 0)
            teams[1].send(tx, 1)
            tx.add("/mvc2/time", "i", int(round(time_left)))
            tx.add("/mvc2/stage", "i", stage)
            tx.add("/mvc2/fight/no", "i", 0)
            tx.add("/mvc2/fight/state", "i", state)
            tx.add("/mvc2/fight/winner", "i", winner)
            tx.add("/mvc2/fight/result", "i", result)
            tx.send()

            if frame % int(max(1, args.fps)) == 0:
                print(f"\rframe {frame:6d}  t={int(time_left):2d}  {team_text(teams[0])} vs {team_text(teams[1])}   "
                      f"bundles={tx.n}", end="", flush=True)
    except KeyboardInterrupt:
        print(f"\nstopped after {frame} frames, {tx.n} bundles.")


if __name__ == "__main__":
    main()
