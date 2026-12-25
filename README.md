<div align="center">

# 💥 xscorch for the WiFi Pineapple Pager 🍍

**Tanks. Wind. A shop full of nukes. And one Pager to pass around.** ☢️

<img src="img/hero.gif" width="720" alt="xscorch on a WiFi Pineapple Pager: the title in flames, a tank aims along a dotted line and fires a nuke, a ton of dirt buries a tank in a canyon, burning napalm fills the valleys between ridges, ten tanks shell each other at once, a cluster bomb, fire runs down a mountain, and a missile splits into five">

**[🚀 Get playing](#-get-playing)** ·
**[🎮 Buttons](#-buttons)** ·
**[💡 Tips](#-tips)** ·
**[👥 Friends](#-friends-one-pager)** ·
**[🧠 How it works](#-how-it-works)** ·
**[🧪 Tests](#-tests)**

[![tests](https://github.com/lmacken/xscorch-pager/actions/workflows/tests.yml/badge.svg)](https://github.com/lmacken/xscorch-pager/actions/workflows/tests.yml)

</div>

[xscorch](http://www.xscorch.org) is the free artillery game that carries on where the DOS
classic Scorched Earth left off in 1991. Take turns, mind the wind, blow up the hill your
neighbour is standing on, and spend the prize money on something worse. This is that game on
the Hak5 WiFi Pineapple Pager, with new graphics code, menus, controls and sound made for it.

**Nothing to buy, nothing else to download.** The game and its data are free software, and
all of it is in one small zip. 📦

## 🤯 What you get

- ☢️ **25 weapons**, from the humble Baby Missile to the Annihilator, with MIRVs, rollers,
  leap frogs, napalm and a Ton of Dirt in between
- 🛡️ **15 kinds of gear**: shields, force fields, magnets, batteries, fuel to drive away
- 🤖 **Seven kinds of computer players**, from *Moron* to *Annihilater* (and *Insanity*)
- 👥 **Up to ten players** on one Pager: pass it around, and nobody sees what you bought
- ⛰️ **Hills that really go away.** Land falls, tanks fall with it, and it hurts
- 🌬️ **Wind, walls and gravity**: concrete, rubber, springs, or a world that wraps around
- 🔊 **Sound on a buzzer**: shells whistle higher and lower as they climb and fall
- 📳 **It shakes when you are hit**
- ⚡ **Smooth**: about 35 pictures a second with shells in the air, measured on a Pager, and
  the processor is two thirds idle

## 🎬 In action

| | |
|:---:|:---:|
| ![The gun turns with a dotted line in front of it, fires, and a huge fireball takes a hill and a tank with it](img/nuke.gif)<br>🎯 Point. Power. Nuke. | ![Ten tanks in shields fire at the same time; fireballs eat the land until one stands on a thin pillar](img/ten.gif)<br>🎆 Ten tanks, all at once |
| ![Hot Napalm fills a valley like a lake, burns, and the tanks in it are gone](img/lava.gif)<br>🌋 The floor is lava: Hot Napalm | ![A shell bursts into a fountain of small bombs that go off together](img/funky.gif)<br>🎉 The Funky Bomb is funky |
| ![A missile splits into five at the top of its arc, and they dig a pit in the plains](img/mirv.gif)<br>🌠 MIRV: one goes up, five come down | ![Burning rain runs down the side of a mountain](img/rain.gif)<br>🌧️ Black Rain, with a chance of fire |
| ![A ball of earth grows between the walls of a canyon until it has buried a tank](img/dirt.gif)<br>⛰️ A Ton of Dirt, delivered | ![A bomb goes off, hops on, goes off, hops on, and gets one tank after the other](img/leapfrog.gif)<br>🐸 Leap Frog: hop, boom, hop, boom |

And when the ground goes, 💬 they have opinions:

<div align="center">
<img src="img/talk.gif" width="480" alt="A tank that has lost the ground under it says: Such senseless violence! I don't understand it.">
</div>

No two battlefields are the same. There are canyons, ridges, mountains, valleys, hillsides and
plains, by night or at sunset, until you are done with them: 🗺️

<div align="center">
<img src="img/lands.png" width="720" alt="The six kinds of land: a canyon, ridges, a mountain, a valley, a hillside and plains">
</div>

And before every round, the best part: 🛒

<div align="center">
<img src="img/shop.gif" width="480" alt="The shop: nukes, funky bombs, MIRVs and shields with their prices, and the money goes down">
</div>

These come from the port itself, dot for dot. Some of the tanks had far more money than you
will start with.

## 🚀 Get playing

**You need** a computer with `curl` and `unzip`, and on the Pager firmware 2.1.0 or later.

### 1️⃣ Get it 📥

```bash
curl -LO https://github.com/lmacken/xscorch-pager/releases/latest/download/xscorch-pager.zip
unzip -o xscorch-pager.zip
```

### 2️⃣ Copy it to the Pager 🔌

Connect the Pager by USB, then:

```bash
ssh root@172.16.52.1 mkdir -p /root/payloads/user/games
scp -O -r xscorch root@172.16.52.1:/root/payloads/user/games/
```

The same again updates it later. Your settings stay.

### 3️⃣ Fire! 💥

On the Pager: **Payloads → Games → xscorch**, and press any button.

### 🔨 Or build it yourself

With `git` and [Podman](https://podman.io) or Docker on Linux (or WSL):

```bash
git clone https://github.com/lmacken/xscorch-pager
cd xscorch-pager
tools/package       # into build/package/xscorch/, and a zip
```

☕ The first time, this downloads OpenWrt's compiler: 700 MB. Then copy
`build/package/xscorch` to the Pager as above.

## 🎮 Buttons

![What every button does](img/buttons.svg)

| | Press | To |
|:---:|---|---|
| 🔄 | ◀ ▶ | turn the gun; hold for faster |
| 💪 | ▲ ▼ | more or less power; hold for bigger steps |
| 🔥 | 🔴 Red | fire |
| 🧨 | 🟢 Green | choose a weapon |
| ⏩ | 🟢 Green, held | hurry the computers up |
| 🛡️ | ⚡ Power | menu: raise a shield, use a battery, drive, scores, sound, quit |

In menus, the D-pad chooses, 🟢 is **OK** and 🔴 is **back**. In the shop, 🟢 or ▶ buys, ◀
sells, ⚡ switches between weapons and gear, and 🔴 is **done**.

## 💡 Tips

- 🌬️ **Read the arrow** in the corner: that is the wind. The longer it is, the more it bends
  your shot.
- ✏️ **Your last shot leaves its trail** until you fire again. Correct from there.
- 📐 **The dotted line** shows where the gun points, and it is longer with more power. What
  wind and gravity make of it is up to you. Too easy? ⚡ → Aiming line turns it off.
- 🛡️ **A shield does nothing in your pocket.** Raise it with ⚡, or buy an Auto Defense, which
  asks you before the round begins.
- ⛏️ **Aim below them.** A tank that falls gets hurt, and a deep hole is hard to shoot out of.
- 🪦 **Mind the neighbours.** A tank that dies may explode, and so may the one beside it. If
  that one is you, 📳.
- 💰 **Money comes from damage**, and from being the last one standing. Unspent money earns
  interest.
- 🤫 **On the train?** ⚡ → Sound and Vibration.

## 👥 Friends, one Pager

**Players** in the main menu sets how many there are, who is human, what they are called and
which of three tanks they drive. When it is somebody else's turn, the screen says *Pass the
Pager to…* and waits, so that what you bought stays your secret.

For chaos, set **Battle → Turns** to *all at once*: everybody aims, and then every shell
flies at the same time. 🎆

There is a lot more to play with:

| | |
|---|---|
| ⚔️ **Battle** | turns, who begins, how deadly the shop is, how big explosions are, how much tanks talk |
| 🌍 **World** | six kinds of land, the sky, walls, gravity, wind, whether dirt and tanks fall |
| 💰 **Money** | what you begin with, interest, a weapons lottery, how shots are paid |
| 🤖 **Computers** | whether they go after humans first (rude), how hard they think |
| 📟 **Pager** | sound, vibration, the aiming line, and everything back to new |

## 🧠 How it works

The Pager is a small machine: a 580 MHz MIPS processor without floating point, and a screen
that is mounted sideways behind a slow bus.

| | |
|---|---|
| 🎮 **The game** | [xscorch](http://www.xscorch.org) 0.2.1 by Jacob Luna Lundberg and Justin David Smith: its physics, weapons, economy and computer players. [`engine/UPSTREAM`](engine/UPSTREAM) lists what was changed. |
| 🧩 **In place of GTK** | A desktop window with menus and a mouse is no use here, so everything you see and press is new, in [`engine/pager/`](engine/pager). |
| 🖥️ **The screen** | The battlefield is 480×200, every dot its own, over a bar with the angle, the power and the wind. Only what has changed is sent to the panel. |
| 🤖 **Lower arcs** | The original is played on a much higher field. Here, the computers look for the highest path that is clear of the hills and stays in the picture. |
| 🎆 **Bombs together** | The parts of a cluster bomb go off at the same time and not one after another, which on a small screen meant a lot of waiting. |
| ⏩ **No waiting** | When only computers are left alive, the round runs three times as fast. ⚡ → *End this round* skips the rest. |
| 🔊 **The buzzer** | It hardly plays anything below 1000 Hz, so all effects are computed for it at the start, booms included. |

Old bugs of the original that are fixed here: spring walls could make shells faster and
faster until the game hung, starting with little money meant never earning any, and a good
number of memory errors and leaks.

## 🧪 Tests

Every push to `main` is tested on GitHub, without a Pager:

- 🤖 **32 battles** between computers, with every kind of wall, turn and wallet, while the
  compiler's memory checkers watch
- 🐒 **Monkeys** press random buttons for an hour and a half of game time
- 📼 **Eight battles in the Pager's own code**, in an emulator of its processor, have to look the
  same as they always did, picture for picture
- 🎯 **The barrel is measured**: it has to point where the shell will go. (Ask us how we know.)
- 🎮 **Every menu** is opened, the shop is shopped in, two players pass the Pager
- 🧨 **Forty broken settings files** do no harm
- 🔊 **The sound** is there, does not clip, and off means off
- 📟 **The payload** gives the Pager everything back, also when the game crashes
- 📦 **The zip** has the program, the data and the licences in it, and starts

To run them yourself:

```bash
tests/setup         # once: the compiler and a container
tests/run           # about a minute, and the first time a few more to build
```

[tests/README.md](tests/README.md) says more.

## 🚧 Not done yet

- 🌐 **The network game** of the original is not in this. Pass the Pager instead.
- 🐢 **Rounds can drag on** when only shielded computers with Baby Missiles are left. That is
  how the original is balanced; hold 🟢, or end the round.

If something breaks, or if a computer called *Moron* keeps beating you, please open an issue!

## 🔧 Hacking on it

| | |
|---|---|
| 🎮 `engine/` | xscorch: `sgame` the game, `sai` the computer players, `data` the weapons |
| 📟 `engine/pager/` | everything that is the Pager's: screen, menus, shop, buttons, sound, motor |
| 📦 `payloads/` | the payload |
| 🛠️ `tools/` | packaging |
| 🧪 `tests/` | the tests |

`engine/Makefile.pager` also builds the game for your own computer and without a screen: it
then takes its buttons from the command line, or plays by itself, and writes pictures to files.
That is how the scenes above were made.
[`pager_headless.c`](engine/pager/pager_headless.c) lists the options.

💣 **Want a new weapon?** They are all in [`engine/data/weapons.def`](engine/data/weapons.def),
in plain text. On the Pager, it is in the `data` folder.

**More for your Pager:** [DOOM](https://github.com/lmacken/doom-pager),
[Duke Nukem 3D](https://github.com/lmacken/duke-pager),
[Redneck Rampage](https://github.com/lmacken/redneck-pager) and
[Tyrian](https://github.com/lmacken/tyrian-pager).

## 📜 Licence

GNU General Public License, [**version 2** only](engine/COPYING), as xscorch itself: the game, its
data, the part for the Pager, and the pictures here. What you build is yours to pass on, under
the same terms.

[LICENSE.txt](LICENSE.txt) says where each licence is, and [NOTICE.txt](NOTICE.txt) names
everybody whose work is in this.

Made by a fan, for nothing. Scorched Earth is Wendell Hicken's; nothing of it is in here. WiFi
Pineapple is a trademark of its owner. Neither of them has anything to do with this. 🍍
