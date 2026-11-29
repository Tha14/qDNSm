# qDNSm

A quick DNS manager/changer/switcher for the PlayStation 3. Change the DNS server you are using on your PS3 directly through the XMB within seconds.

Pick a DNS server from a list and qDNSm writes it into the console's network
configuration. By default it also restarts the Internet Connection so the new DNS
takes effect immediately. It runs as a VSH plugin on the XMB, alongside webMAN,
multiMAN and the rest of the homebrew menu stack.

![qDNSm on the XMB](resources/qDNSm_menu_loop.webp)

Works on **CFW** and **PS3HEN**, on CEX, PEX, D-PEX and DEX-mode consoles.

![GitHub Downloads](https://img.shields.io/github/downloads/Tha14/qDNSm/total?style=for-the-badge)


## Contents

- [Requirements](#requirements)
- [Installing](#installing)
  - [With the installer (recommended)](#with-the-installer-recommended)
  - [Manually](#manually)
- [Using it](#using-it)
  - [Automatic DNS switching (default, recommended)](#automatic-dns-switching-default-recommended)
  - [Manual Internet Connection toggling (fallback)](#manual-internet-connection-toggling-fallback)
  - [OpenSpy patching](#openspy-patching)
  - [Updating DNS servers and supported games lists](#updating-dns-servers-and-supported-games-lists)
- [Building from source](#building-from-source)
- [LLM disclosure](#llm-disclosure)
- [Credits](#credits)

---

## Requirements

- PS3 with CFW **or** PS3HEN (on OFW/HFW)
- The SPRX loaded at boot via `boot_plugins.txt`
- The qDNSm entry must be **above** webMAN MOD's `webftp_server.sprx` /
  `webftp_server_lite.sprx` entry in that file

---

## Installing

### With the installer (recommended)

`qDNSm-Installer.pkg` installs the plugin for you. Get the latest version from the
[releases page](https://github.com/Tha14/qDNSm/releases). Install it like any other
package, launch **qDNSm installer** from the XMB, and it will:

- copy `qDNSm.sprx` to `/dev_hdd0/plugins/`
- copy `qDNSmNetLib.sprx` and `qDNSmOpenSpy.sprx` to `/dev_hdd0/plugins/qDNSm_modules/`
- copy the language catalogs to `/dev_hdd0/plugins/qDNSm_lang/`
- add `qDNSm.sprx` to the **top** of `/dev_hdd0/boot_plugins.txt`, ahead of webMAN MOD
- offer to uninstall later, which removes them again
- offer to reboot when it's done

Pick **Yes** to install or **No** to uninstall, then let it reboot. Once it has
run you can delete the installer itself — nothing else depends on it.

### Manually

qDNSm is loaded as a boot plugin. Take `qDNSm.sprx`, the `qDNSm_modules` folder (with `qDNSmNetLib.sprx` and `qDNSmOpenSpy.sprx`) and the `qDNSm_lang` folder from the [releases page](https://github.com/Tha14/qDNSm/releases) and put them in
`/dev_hdd0/plugins/`, then point `/dev_hdd0/boot_plugins.txt` at `qDNSm.sprx`:

```
/dev_hdd0/plugins/qDNSm.sprx
```

> **Warning: qDNSm must load before webMAN MOD.** The `qDNSm.sprx` line must be
> **higher in `boot_plugins.txt`** than `webftp_server.sprx` and
> `webftp_server_lite.sprx`. webMAN MOD patches memory while it starts (see
> [webMAN-MOD issue #447](https://github.com/aldostools/webMAN-MOD/issues/447)),
> and a VSH plugin listed after it can freeze before it ever runs, leaving the
> console stuck on the HEN loading screen. The installer places qDNSm at the top
> automatically; if you edit the file by hand or use a launcher, move the qDNSm
> line above both webMAN entries. For example:
>
> ```
> /dev_hdd0/plugins/qDNSm.sprx
> /dev_hdd0/plugins/webftp_server.sprx
> ```
> It is highly suggested that you use webMAN MOD lite sintead of full unless you
> need the additional features otherwise you risk tunning out of memory.

**Do not add `qDNSmNetLib.sprx` or `qDNSmOpenSpy.sprx` to `boot_plugins.txt`.** They are not boot plugins and must never be loaded at boot; they live in `qDNSm_modules/` beside `qDNSm.sprx` and are loaded on demand. The network module updates the DNS/game lists and the OpenSpy module applies the runtime patch. The files in `qDNSm_lang/` are on-demand language catalogs, not plugins.

English is built into `qDNSm.sprx`. If a selected language file is missing or invalid, qDNSm uses English while keeping the selected language in `qDNSm.ini`; install the catalog later and the choice takes effect on the next load.

You may then reboot in order for the plugin to load.

Some launchers manage `boot_plugins.txt` for you — if you use one, add the path
there instead of editing the file by hand.

### Config file

The server list and settings, including the selected **Language**, live in
`qDNSm.ini`, created next to wherever the SPRX is loaded from (normally
`/dev_hdd0/plugins/`). It is written when you change a setting or add or remove
a server and read on launch. Delete it and qDNSm rebuilds the defaults.

---

## Using it

To open the menu while in the XMB you need to press R1 + R2 + R3 at the same time.
You can be holding down each of these buttons so triggering the menu open is pretty relaxed.

![qDNSm loaded](resources/qDNSm_loaded.png)

The menu lists every server in your config. Selecting one applies it and, with
**Auto reconnect** enabled (the default), restarts the Internet Connection.

- **Square** — edit the highlighted server
- **Triangle** — delete the highlighted server
- **Circle** — back
- **Add new DNS server** — add your own name and its primary IP address
- **OpenSpy patch** — replace GameSpy with OpenSpy in a supported running game
- **Instructions** — step-by-step guides for the OpenSpy patch and manual Internet Connection toggling

Under **qDNSm options**:

| option | what it does |
|---|---|
| Secondary DNS | the secondary resolver paired with every server |
| Startup notification | show a notification when the plugin loads |
| Auto reconnect | restart the Internet Connection after applying DNS; on by default |
| Show supported games | show the supported-games panel for the highlighted server; on by default |
| Language | interface language: **Auto** (follow the console), English, Deutsch, Español, Français, Italiano, Português (Brasil), Português (Portugal), Русский, Polski, 日本語, or 简体中文 |
| Update DNS list | download and apply the latest DNS server list; also refreshes the supported-games list when **Show supported games** is on |
| About | version and credit |
| Restore defaults | reset the server list to the shipped list |

Under **Instructions**:

- **OpenSpy patch** — the full step-by-step patch guide
- **How to use manually** — the manual Internet Connection toggle steps

### Automatic DNS switching (default, recommended)

qDNSm writes the DNS settings. The console still has to rebuild its connection to
apply them — by default, qDNSm does that for you.

1. Leave **Auto reconnect** on under **qDNSm options** (it is on by default).
2. Pick a DNS server from the list.
3. Wait for the `DNS was changed to <server>.` notification. qDNSm restarts the
   Internet Connection for you.
4. Start the game you want to play.

> **If automatic reconnect fails:** open **qDNSm options**, turn **Auto reconnect**
> off, select the server again, then follow the manual steps below.

### Manual Internet Connection toggling (fallback)

Use this when **Auto reconnect** is off. The same steps are in **Instructions →
How to use manually**.

1. Pick a DNS server from the list.
2. Go to **Settings > Network Settings**.
3. Press X on **Internet Connection**.
4. Select **Disable**.
5. Press X on **Internet Connection** again.
6. Select **Enable**.
7. You're now using the DNS server you picked.

### OpenSpy patching

**OpenSpy patch** rewrites the GameSpy service addresses and key in a supported
game that is already running, so the game can use OpenSpy instead. The same steps
are in **Instructions → OpenSpy patch**.

1. Sign out of PSN first.
2. Start a supported game and wait for its title screen or menu.
3. Open the XMB, then open qDNSm.
4. Wait for the XMB icons in the background to finish loading.
5. The yellow HDD LED on the front of the console should stop blinking.
6. When the icons are loaded and the HDD is idle, select **OpenSpy patch**.
7. Wait for the confirmation notification.
8. Exit the XMB and go online in the game and PSN.

The option reports when no game is running, when the game is not supported, or
when the patch fails. The **Show supported games** panel and the **Game
Directory** show the titles known to the patch; search for `OpenSpy` in the
directory to list them.

### Updating DNS servers and supported games lists

qDNSm can update the DNS server list and the supported games list automatically.
Set **qDNSm options → Automatic list update** to `Off`, `1 Day`, `2 Days`,
`5 Days`, or `7 Days`. The default is `Off`, and changing the interval starts a
fresh wait. The check runs about 15 seconds after qDNSm loads and is skipped
while a game is active or VSH memory is low. If a game starts during an update,
the update is cancelled without counting as an attempt. Consoles without a
usable clock use a 12-load counter instead of a day interval whenever automatic
updates are enabled. To update immediately instead, select **qDNSm options →
Update DNS list** and wait for the confirmation notification. Manual updates
also refuse to start while VSH memory is low.

---

## Building from source

### The plugin

Requires Visual Studio 2013+ and the Sony PS3 SDK (4.75 or newer) with the Visual
Studio integration installed.

Three directories under `vendor/` are deliberately **not** committed and have to
be restored before the plugin will build:

| directory | size | why |
|---|---|---|
| `vendor/PSL1GHT` | 17M | compiler and runtime sources |
| `vendor/securetool` | 1.6M | Sony signing binaries |
| `vendor/scetool` | 232K | signing tool and its key set |

They are large, binary and each obtainable from its own project, so carrying them
in the repository isn't worth it. Everything else the plugin links against —
`vendor/VirtualShell`, `vendor/sysutil` — is committed.

`vendor/VirtualShell` matters most: it is the interface layer this project is
built on, and a fresh clone will not compile without it.

Build configuration: **`Release | PS3`**

Output lands in:

```
bin/Release-PS3/qDNSm.prx           raw linked module, not deployed
bin/Release-PS3/qDNSm.sprx          signed — this is what you install
bin/Release-PS3/qDNSmNetLib.sprx    signed on-demand update helper
bin/Release-PS3/qDNSmOpenSpy.sprx   signed on-demand OpenSpy helper
```

Signing happens automatically in the post-build step. See
[`docs/SIGNING.md`](docs/SIGNING.md) for how the key set is
chosen and why each signed file covers both CFW and HEN.

### The installer

The installer is a separate PPU EXEC EBOOT under `installer_src/`, built with
PSL1GHT rather than the SDK, so it needs Docker rather than Visual Studio:

```bash
docker run --rm -v "$PWD:/work" ps3dev/ps3dev:submodules bash -lc \
  'export PSL1GHT=/usr/local/ps3dev PS3DEV=/usr/local/ps3dev && cd /work/installer_src && make pkg'
```

Build the plugin and both helper modules first — the packaging step copies their
SPRX files in, so a stale module will be packaged with no warning.

To **repackage** after building either binary, without rebuilding anything:

```bat
package-installer.bat
```

That takes `bin\Release-PS3\qDNSm.sprx`, `bin\Release-PS3\qDNSmNetLib.sprx`,
`bin\Release-PS3\qDNSmOpenSpy.sprx` and `bin\Release-PS3\installer\EBOOT.BIN` as
they are and puts them in `bin\Release-PS3\qDNSm-Installer.pkg`, with the two
modules under `USRDIR/qDNSm_modules/`. It needs Python 3 and nothing else.

On Linux, `packaging/make-pkg.py` does the same repackaging and stages the
current binaries into the staging tree by default:

```bash
python3 packaging/make-pkg.py --contentid=UP0001-NPUB72381_00-0000000000000000 \
    bin/Release-PS3/installer/pkgwork/NPUB72381/ \
    bin/Release-PS3/qDNSm-Installer.pkg
```

Pass `--no-stage` when the staging tree has already been assembled.

See [`installer_src/README.md`](installer_src/README.md) for details.

---

## LLM disclosure

Most of this was written by hand, but there was assistance by an LLM with the documentation and
some of the scripts for generating packages, writing and running tests, tracking down and 
fixing bugs, some auditing and finding mistakes I made during debugging and development.

---

## Credits

qDNSm is built on **[RouLetteVshMenu](https://github.com/TheRouletteBoi/RouLetteVshMenu)
by [TheRouletteBoi](https://github.com/TheRouletteBoi)** — the VSH menu, SPRX
loader and mod-menu framework this project started from, and the source of the
`VirtualShell` interface layer vendored under `vendor/`.

MIT licensed, © 2022 TheRouletteBoi.

Other components — `PSL1GHT`, `scetool` and `securetool` (restored separately, see
Building) and `vendor/sysutil` — come from the Sony PS3 SDK.

qDNSm itself: © 2026 Tha_14.

Morinkashi™ for the idea of incorporating the OpenSpy runtime patcher.

Initial translations were produced with [DeepL](https://www.deepl.com/).

See [`LICENSE`](LICENSE).
