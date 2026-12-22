<p align="center"><img src="docs/x3inferno-title.png" alt="x3Inferno" width="860"></p>

<p align="center">
  <a href="https://github.com/Alexr03/x3Inferno/releases/latest"><img src="https://img.shields.io/github/v/release/Alexr03/x3Inferno?color=008cff&label=download" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/game%20build-1.0.2.1-008cff" alt="Game build 1.0.2.1">
  <img src="https://img.shields.io/badge/license-MIT-008cff" alt="MIT licence">
</p>

x3Inferno makes a crashed plane burn: a line of fire along the wreck and a black smoke column that
stands over it for minutes. It is one DLL with its own in-game menu: no script extender, nothing
else to install.

<p align="center"><img src="docs/x3inferno-menu.png" alt="The x3Inferno menu" width="460"></p>

## What it does

When a plane crashes in the game there is one huge fireball, gone in about two seconds, and then
nothing: no fire, almost no smoke. A real crash burns for a long time and can be seen for miles.

- **The wreck burns.** A line of fire about 48 m long lies along the crash site, on the ground,
  for three minutes by default. It dies down over the second half of that time.
- **A smoke column.** Black smoke rises about 260 m over the fire and leans away from it. It
  outlasts the fire and thins out at the end.
- **A slower fireball.** The game's own explosion takes three times as long, so it rolls up
  and does not just flash.
- **The explosion's smoke hangs.** The cloud the fireball leaves stays for about five times as
  long and grows as it does, while the flames in it play at their own speed.
- **Seen from far away.** The game stops drawing its effects between 40 and 800 m. x3Inferno
  draws its fire, its smoke and the explosion out to 4 km.
- **Helicopters too**, with a switch of their own.

Everything is a setting: how long the wreck burns, how large the fire and smoke are, how slow the
fireball is, how long its cloud hangs and how large it grows.

## Examples

A crashed airliner a minute or so after it came down.

<p align="center"><img src="docs/x3inferno-example-1.png" alt="A crashed airliner on the apron under a tall black smoke column, a line of fire at its base" width="860"></p>

The fire lies along the wreck, on the ground, and the smoke starts from all along it.

<p align="center"><img src="docs/x3inferno-example-2.png" alt="Fire along a broken fuselage with two thick columns of black smoke above" width="860"></p>

The same kind of crash from three distances. Without x3Inferno there would be nothing to see in
any of them a few seconds after the crash.

<p align="center"><img src="docs/x3inferno-example-3.png" alt="The smoke column seen from near, from further off and from far across the airport" width="860"></p>

## Install

1. Download the zip from [Releases](https://github.com/Alexr03/x3Inferno/releases/latest) and unzip it.
2. Drag `x3Inferno.dll` into your runner's mods folder (make the folder if it is not there):
   - Vodka 0.7.0 and later: `mods` beside `vodka.exe`.
   - larp, and Vodka before 0.7.0: `%LOCALAPPDATA%\larp\mods`.
3. Start the game and press **Insert**.

To update, drag the new `x3Inferno.dll` over the old one; your settings in `x3inferno.ini` stay.
To remove x3Inferno, delete `x3Inferno.dll`, and `x3inferno.ini` and `x3inferno.log` beside it.

x3Inferno is for game build 1.0.2.1. On any other build it does nothing and says so in
`x3inferno.log`.

## The menu

| Key | Does |
| --- | --- |
| Insert | Opens and closes the menu |
| Up, Down | Move between rows |
| Left, Right, Enter | Change the row |
| Backspace, Escape | Close |

While the menu is open, these keys do not reach the game. A change takes effect at once, on a
wreck that is already burning too.

| Menu row | Choices | Starts at |
| --- | --- | --- |
| Wrecks burn and smoke | On, Off | On |
| Helicopters too | On, Off | On |
| Burn time | 30 to 600 s | 180 s |
| Fire and smoke size | 50 to 300% | 100% |
| Fireball length | 100 to 600% of the game's | 300% |
| Explosion smoke hangs | 100 to 1000% of the game's | 500% |
| Explosion smoke grows to | 100 to 400% | 250% |
| Test: blow up a plane nearby | Enter sets off a plane explosion 25 m from you | |

## Settings file

The menu saves to `x3inferno.ini`, beside the DLL ([the one in the repository](config/x3inferno.ini) has
every setting with a note). You can edit it by hand too; a change takes effect within half a
second.

| Setting | Default | Meaning |
| --- | --- | --- |
| `open_key` | 45 | The key that opens the menu, a [Windows virtual-key number](https://learn.microsoft.com/windows/win32/inputdev/virtual-key-codes). 45 is Insert. |
| `enabled` | 1 | 1: a crashed aircraft's wreck burns and smokes. |
| `helicopters` | 1 | 1: helicopters too, not only planes. |
| `duration` | 180 | Seconds a wreck burns and smokes, 30 to 600. |
| `size` | 100 | Size of the fire and the smoke column, in percent, 50 to 300. |
| `fireball` | 300 | How long the game's own plane fireball lasts, in percent, 100 to 600. 100 leaves it alone. |
| `smoke_time` | 500 | How long the explosion's own smoke cloud hangs, in percent, 100 to 1000. |
| `smoke_size` | 250 | How large that cloud grows while it hangs, in percent, 100 to 400. |
| `test` | 0 | Each new number sets off a plane explosion 25 m east of you. The menu's last row does this. |
| `log_explosions` | 0 | 1: every explosion the game makes goes in `x3inferno.log`, with its kind and place. |

## Good to know

- **Every crash gets an airliner's fire.** A private jet or a helicopter burns as large as a
  wide-body; the size setting is the only way to change that for now.
- **The game clears the wreck away when you look elsewhere.** The fire and smoke stay, over an
  empty patch of ground. Keeping the wreck is not built yet.
- **An aircraft that blows up high in the air leaves no fire.** More than 40 m up, the wreck
  comes down somewhere else, and x3Inferno does not follow it yet.
- **Four wrecks burn at a time.** A fifth puts out the oldest. Explosions within 30 m of a
  burning wreck count as the same wreck.
- **The smoke leans east.** It does not follow the game's wind.
- **On a slope the fire can sit low.** The ground is taken as the lowest point within 30 m of
  the crash, so that the fire is not put on top of the fuselage.
- **Helicopters keep the game's fireball.** Only the plane explosion is slowed; a crashed
  helicopter still gets the fire and the smoke. A real helicopter crash has not been tried.
- **The draw distance of the wreck's own fire and smoke has not been seen working in this
  build.** It was tried by hand in the running game, and the mod now asks for it another way.
- **Other mods.** With ViceHook loaded, x3Inferno uses its script thread; without it, it rides
  on calls the game's own scripts make.

## Build it yourself

Visual Studio with its C++ tools and CMake:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

`build\Release\x3Inferno.dll` is the mod. `python scripts/check-addresses.py <game exe>` checks
every address it uses against the executable, and `python scripts/make-images.py <fonts> [<screenshots>]`
redraws the pictures in `docs`. How it works, and what is known of the game's explosions and
particle effects, is in [docs/notes.md](docs/notes.md).

## Releases

The version is in `CMakeLists.txt` (`project(x3inferno VERSION ...)`) and has a section in
[CHANGELOG.md](CHANGELOG.md). Pushing a branch `release/<version>` makes GitHub build the DLL and
publish `x3Inferno-v<version>.zip` as `v<version>`, with that section as its notes.

## Licence

MIT; see [LICENSE](LICENSE). The pictures are set in Chakra Petch and Barlow (SIL Open Font
License). The particle effect names and the natives that start them come from
[Kerosene](https://github.com/ACDevkit/Kerosene)'s research (MIT), and the explosion's arguments
from [VISE](https://github.com/letilav0/VISE)'s (MIT).
