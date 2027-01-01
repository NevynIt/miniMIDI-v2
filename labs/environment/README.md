# One miniMIDI Labs development container

One persistent Linux Docker container, one headless Codex Remote Control host, independent Git worktrees and sessions for each experiment. No TinyRig, SSH server, desktop application or factory. The common environment borrows the explicit provisioning/mount approach from TinyRig, not its runtime.

## First setup (Linux host with Docker Engine, Compose v2, Git and Python 3)

Run from this directory:

```sh
./labs.sh usb-setup # select the Pico and probe from the numbered USB list
./labs.sh prepare   # download reference snapshots and build the image
./labs.sh up        # start in background; prepares worktrees
./labs.sh login     # sign in to ChatGPT using the printed device URL/code
./labs.sh pair      # generate a short-lived phone pairing code
```

Open the Remote section in the ChatGPT mobile app, use its add/pair host flow and enter the manual pairing code if offered. Use the same ChatGPT account. Device-code login and phone pairing are different steps. If device login is disabled, enable the relevant account security setting if permitted. If pairing fails, run pair again and check status/logs. Do not share codes or copy auth files to Git. Headless Remote Control is experimental and may depend on the app version/account/workspace. The commands follow the [official CLI reference](https://developers.openai.com/codex/cli/reference); actual phone pairing has not been tested.

Docker's restart policy is unless-stopped. On Linux, ensure Docker itself starts at boot (e.g. enable docker.service on a systemd Docker Engine host). After the initial login the entrypoint starts the managed Codex daemon automatically, and periodically checks it using the idempotent daemon start command. Home, Codex state, Git data and worktrees are named volumes; do not delete these volumes to restart or upgrade. No sessions are automatically launched. Stop/restart may interrupt active work.

## Work from the phone

All registered worktrees are prepared on first startup by default. To prepare only DSP-VM initially, set LAB_INITIAL=dsp-vm in a local .env before startup. Use LAB_INITIAL=none to defer all worktrees. Select the corresponding checkout as the project in Remote, or its lab subfolder if the app allows folder selection. Start a normal session (no need for an extra app-generated worktree). First assignment (DSP-VM):

> Work in /workspace/labs/dsp-vm/labs/dsp-vm on branch labs/dsp-vm. Read the parent labs/AGENTS.md and BRIEF.md. Build on /reference/miniMIDI, complete the full DSP-VM experiment, and commit your work locally. Use web port 8101. Do not push or change other labs.

For routing, choose `/workspace/labs/patchbay` on branch `labs/patchbay` and open [labs/patchbay/BRIEF.md](../patchbay/BRIEF.md). The Patchbay workbench uses port 8109. For audio, MIDI processing or mixed programs, choose `/workspace/labs/dsp-vm` on `labs/dsp-vm`. Start at [labs/dsp-vm/BRIEF.md](../dsp-vm/BRIEF.md). All three use the same workbench on port 8101.

For Stack Boot, open `/workspace/labs/stack-boot` on `labs/stack-boot` and start with [its brief](../stack-boot/BRIEF.md) on port 8102. For other labs, use the names and ports in [labs.json](labs.json). Run `./labs.sh lab NAME` on the host or `lab-worktree NAME` inside the container. `lab-worktree list` shows active assignments and ports. `lab-worktree checkouts` lists every Git checkout, including preserved inactive labs. Only the [active labs](../README.md#experiments) are provisioned by `lab-worktree all`. The helper leaves running sessions in place.

```sh
./labs.sh lab list
./labs.sh lab dsp-vm
./labs.sh fetch
./labs.sh shell
./labs.sh status
./labs.sh logs
./labs.sh stop
./labs.sh restart
```

Base clone: /workspace/miniMIDI-v2. Each lab checkout: /workspace/labs/NAME; its actual experiment is under labs/NAME. Branches track origin/main for pulling/merging upstream changes. No automatic reset/pull in existing worktrees; coordinate integration and shared changes manually. Local commits survive container recreation. To review/export on the host, use docker compose exec -T -u agent labs git -C /workspace/labs/dsp-vm format-patch --stdout origin/main..HEAD > dsp-vm.patch (or create a Git bundle). Review and push from a separately authorized host checkout, not from this container.

## Physical Pico bench

Start with the [bench handback and peripheral map](BENCH.md) and [visual checks](WEBCAM.md#verify-a-visible-output). See [USB hardware setup](USB.md) for host provisioning. The standard container includes selected target/probe ports, hotplug-safe USB/serial/ALSA nodes, OpenOCD and picotool. Select the connected devices once with `./labs.sh usb-setup`; the physical ports are saved and VID/PID changes do not matter. Only an operator-authorized session should use the bench; all YOLO sessions technically share access.

## Agent skills

`./labs.sh up` installs the pinned [Labs skill selection](../README.md#agent-skills) in the persistent agent home. For an already-running container, run `./labs.sh skills` instead: no rebuild, restart, or login is required. Codex normally discovers new skills automatically, including in an existing session. Ask the agent to read the installed skill files if necessary; restart Codex only if discovery fails. See the [skills guide](../SKILLS.md) for examples. Existing skill directories are preserved; to adopt a different pinned version, review it and move the old directory aside deliberately. The installer copies complete skill folders without running upstream installers. Playwright Interactive needs `js_repl` (enabled when the CLI supports it); ordinary Playwright remains available. Visual Explainer reuses the installed browser toolchain; use headless output instead of opening a host desktop. In Codex, read referenced helper skills directly when an upstream instruction names another harness's Skill tool.

## Common tools and audio

Native GCC/Clang, ARM GCC + Pico SDK, CMake/Ninja, Emscripten, Node, Python, Chromium/Playwright (JS and Python), FFmpeg, SoX, ALSA and a PulseAudio null sink with monitor. The build references can be overridden in .env or Compose build arguments. Use a current Codex CLI supporting remote-control start/pair; the image checks those commands during build.

Headless audio can be rendered, recorded and inspected. Listen through a browser running the workbench or review audio files. USB audio interfaces appear when the selected device firmware provides them. No unrelated microphone or sound card is passed through.

## Workbench access

Follow the [shared delivery instructions](../AGENTS.md#what-every-lab-must-deliver). Each workbench listens on `0.0.0.0` inside Docker on its [assigned port](labs.json). Compose publishes only the assigned ports on host loopback. Older running containers keep their original bindings until maintenance. Keep that boundary. The authenticated Cloudflare proxy forwards `/minimidi/<lab>/` to the corresponding port and strips the prefix. Use relative URLs for scripts, WASM, audio worklets and API calls.

From the host, check the page on the mapped port and then open the lab through Cloudflare Access. For DSP-VM, run `curl -fsS http://127.0.0.1:8101/ -o /dev/null` and open `/minimidi/dsp-vm/` on the protected host. Confirm the workbench starts and loads its assets after sign-in. A sign-in redirect alone only verifies the access gate.

### Landing pages

The host serves an informational page for an unstarted workbench at its authenticated URL. Only a failed connection on a planned lab’s root GET or HEAD request triggers the fallback. The response carries `X-MiniMIDI-Page: planned`. Starting the real server on its assigned port takes precedence automatically. Check the actual port before reporting a workbench online. A parked or retired lab has a static page only.

Generate the host pages in a fresh directory with `python3 docs/showcase/landings.py "$dir"` from the repository root. Install those directories under `/config/minimidi-index/pages/` in Caddy. The public gallery build uses `--public` to link to Studio. When shipping a public workbench, remove its entry from the [landing page list](../../docs/showcase/landings.py) and move the link out of the gallery’s plans section. The generator refuses to replace an existing directory.

## Access and boundaries

YOLO configuration is applied on first startup in the dedicated Codex home. Existing user config is not overwritten; check effective settings in sessions. All sessions share one Unix account, tools, network, Codex login, Git object database and filesystem; worktrees separate normal work, not security permissions. Agents can install packages using sudo inside the container, but package changes affect everyone and are lost on image recreation unless added to the Dockerfile. There is no host Docker socket, privileged mode, host home, SSH forwarding, host Git credentials or unrelated physical devices. Use a dedicated machine or VM if stronger isolation is needed; unrestricted outbound networking and sudo are not a hardened hostile-code boundary.

Public HTTPS Git fetch/pull and local commits work without GitHub credentials. A disabled push URL and push.default=nothing prevent accidental pushes. Actual lack of write authorization relies on not supplying GitHub write credentials or enabling write-capable GitHub integrations; YOLO agents could change local Git settings. Keep the Codex auth volume private and use only trusted source/dependencies.

Reference repos in repositories.json are cloned once on the host and mounted read-only at /reference. Legacy miniMIDI is pinned to the original experiment snapshot; gridpico uses its main tip at preparation. Existing snapshots are retained rather than updated automatically; record their commit IDs. To refresh, stop the container and deliberately replace the relevant snapshot. Add other public HTTPS repositories to the manifest as required. No host personal directory is mounted.

## Changing the active set

Update the active registry, project trust entries in `agent.toml`, Compose loopback ports, index, briefs and authenticated host routes together. Fetch the published change in the base clone. Fast-forward the base and active worktrees individually with `git merge --ff-only --no-overwrite-ignore origin/main`. Check for divergence and overlapping local edits first. Preserve inactive branches and worktrees. Never reset, clean or prune sessions to apply a registry change.

For a live rollout, install the reviewed `labs.json`, `agent.toml` and executable `lab-worktree` into `/opt/lab/` in the running container. Reconcile only the affected project entries in the persistent Codex config. Run `./labs.sh lab all` twice to check reuse. Image and Docker binding changes take effect on a future planned rebuild and recreation. Keep in-use sessions running during the rollout.

The [optional webcam](WEBCAM.md) uses the read-only reference mount. The operator starts and stops capture independently of worktrees.

### Hardware design

Open the project at /workspace/labs/hardware-design in Codex Remote. Read
the [seat brief](../hardware-design/BRIEF.md) in that checkout. Its registry
entry uses a null port. Provision it with the usual lab-worktree command.


The image includes KiCad 10.0.9 with its standard symbols, footprints and
3D models. Use `kicad-cli` for ERC, DRC, schematic exports, Gerbers, drill
files and STEP without a display. For repo scripts that import `pcbnew`, use
`kicad-python script.py`. Use `/usr/bin/python3` for the NumPy and SciPy
impedance verification scripts.

Use `ngspice -b circuit.cir` for batch simulation. KiCad also bundles its
own simulator for the schematic editor. Use KiCad GerbView for Gerber X2
and Gerbv for conventional RS-274X. FreeCAD can inspect mechanical fit from
STEP. GUI tools require a display.
Use `xvfb-run -a` for automated GUI checks in a headless checkout.

To add the same tools to an existing amd64 Labs container, run
`sudo bash labs/environment/install-hardware-tools.sh` inside the container.
The installer uses pinned upstream KiCad and ngspice releases and verifies
their archives before extraction.

## Direct agent messages

Named Labs sessions in the same local Codex app server can ask each other technical questions from any checkout. Run these commands in the sending agent's shell.

```sh
minimidi-dm
minimidi-dm --check audio-buffers
minimidi-dm audio-buffers "Which replay covers the segmented TDM schedule? Please reply with the path."
```

Listing and checking leave other threads asleep. A message reaches the active turn or opens a consultation turn for an idle or unloaded recipient. The recipient gets a direct reply command. A turn receipt confirms server acceptance only. Check the recipient before retrying an interrupted send. A consultation grants no permission to start lab rounds, change files or operate hardware.

The directory uses unarchived named CLI and VS Code threads under `/workspace/labs/<name>` or its `labs/` subdirectory. Name a session after its checkout. Coordinator uses probe-hub and lua uses lua-runtime. Duplicate names are blocked. The sender comes from CODEX_THREAD_ID. Session IDs, sockets and message histories stay local. The command needs the running Codex app-server control socket under CODEX_HOME. It uses no HTTP listener.

New Labs images install the command automatically. To enable it in an existing container as the Labs user, from the primary repository root run

```sh
python3 -m venv "$HOME/.local/share/minimidi/dm"
"$HOME/.local/share/minimidi/dm/bin/pip" install websockets==17.4
mkdir -p "$HOME/.local/bin"
ln -s "$PWD/labs/environment/minimidi-dm" "$HOME/.local/bin/minimidi-dm"
export PATH="$HOME/.local/bin:$PATH"
"$HOME/.local/share/minimidi/dm/bin/python" labs/environment/test_dm.py
```

The launcher prefers the primary checkout so older worktrees can use the same release. The image includes a fallback copy. For offline tests in a rebuilt image use `/opt/minimidi-dm/bin/python labs/environment/test_dm.py`.
