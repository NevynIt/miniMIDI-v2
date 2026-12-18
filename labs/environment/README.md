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

All thirteen worktrees are prepared on first startup by default. To prepare only DSP-VM initially, set LAB_INITIAL=dsp-vm in a local .env before startup. Use LAB_INITIAL=none to defer all worktrees. Select the corresponding checkout as the project in Remote, or its lab subfolder if the app allows folder selection. Start a normal session (no need for an extra app-generated worktree). First assignment (DSP-VM):

> Work in /workspace/labs/dsp-vm/labs/dsp-vm on branch labs/dsp-vm. Read the parent labs/AGENTS.md and BRIEF.md. Build on /reference/miniMIDI, complete the full DSP-VM experiment, and commit your work locally. Use web port 8101. Do not push or change other labs.

For routing, choose `/workspace/labs/patchbay` on branch `labs/patchbay` and open [labs/patchbay/BRIEF.md](../patchbay/BRIEF.md). The Patchbay workbench uses port 8109. For audio, MIDI processing or mixed programs, choose `/workspace/labs/dsp-vm` on `labs/dsp-vm`. Start at [labs/dsp-vm/BRIEF.md](../dsp-vm/BRIEF.md). All three use the same workbench on port 8101.

For other labs, use the names and ports in [labs.json](labs.json). Run `./labs.sh lab NAME` on the host or `lab-worktree NAME` inside the container. `lab-worktree list` shows checkouts, ports and the roles of the collaborating music labs. The helper leaves running sessions in place.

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

See [USB hardware setup](USB.md). The standard container includes selected target/probe ports, hotplug-safe USB/serial/ALSA nodes, OpenOCD and picotool. Select the connected devices once with `./labs.sh usb-setup`; the physical ports are saved and VID/PID changes do not matter. Only an operator-authorized session should use the bench; all YOLO sessions technically share access.

## Agent skills

`./labs.sh up` installs the pinned [Labs skill selection](../README.md#agent-skills) in the persistent agent home. For an already-running container, run `./labs.sh skills` instead: no rebuild, restart, or login is required. Codex normally discovers new skills automatically, including in an existing session. Ask the agent to read the installed skill files if necessary; restart Codex only if discovery fails. See the [skills guide](../SKILLS.md) for examples. Existing skill directories are preserved; to adopt a different pinned version, review it and move the old directory aside deliberately. The installer copies complete skill folders without running upstream installers. Playwright Interactive needs `js_repl` (enabled when the CLI supports it); ordinary Playwright remains available. Visual Explainer reuses the installed browser toolchain; use headless output instead of opening a host desktop. In Codex, read referenced helper skills directly when an upstream instruction names another harness's Skill tool.

## Common tools and audio

Native GCC/Clang, ARM GCC + Pico SDK, CMake/Ninja, Emscripten, Node, Python, Chromium/Playwright (JS and Python), FFmpeg, SoX, ALSA and a PulseAudio null sink with monitor. The build references can be overridden in .env or Compose build arguments. Use a current Codex CLI supporting remote-control start/pair; the image checks those commands during build. No toolchain or browser build has yet been executed for this environment.

Headless audio can be rendered, recorded and inspected. Listen through a browser running the workbench or review audio files. The selected Pico USB audio interfaces are available. No unrelated microphone or sound card is passed through.

## Workbench access

Follow the [shared delivery instructions](../AGENTS.md#what-every-lab-must-deliver). Each workbench listens on `0.0.0.0` inside Docker on its [assigned port](labs.json). Compose publishes ports 8101–8113 on host loopback only. Keep that boundary. The authenticated Cloudflare proxy forwards `/minimidi/<lab>/` to the corresponding port and strips the prefix. Use relative URLs for scripts, WASM, audio worklets and API calls.

From the host, check the page on the mapped port and then open the lab through Cloudflare Access. For DSP-VM, run `curl -fsS http://127.0.0.1:8101/ -o /dev/null` and open `/minimidi/dsp-vm/` on the protected host. Confirm the workbench starts and loads its assets after sign-in. A sign-in redirect alone only verifies the access gate.

## Access and boundaries

YOLO configuration is applied on first startup in the dedicated Codex home. Existing user config is not overwritten; check effective settings in sessions. All sessions share one Unix account, tools, network, Codex login, Git object database and filesystem; worktrees separate normal work, not security permissions. Agents can install packages using sudo inside the container, but package changes affect everyone and are lost on image recreation unless added to the Dockerfile. There is no host Docker socket, privileged mode, host home, SSH forwarding, host Git credentials or unrelated physical devices. Use a dedicated machine or VM if stronger isolation is needed; unrestricted outbound networking and sudo are not a hardened hostile-code boundary.

Public HTTPS Git fetch/pull and local commits work without GitHub credentials. A disabled push URL and push.default=nothing prevent accidental pushes. Actual lack of write authorization relies on not supplying GitHub write credentials or enabling write-capable GitHub integrations; YOLO agents could change local Git settings. Keep the Codex auth volume private and use only trusted source/dependencies.

Reference repos in repositories.json are cloned once on the host and mounted read-only at /reference. Legacy miniMIDI is pinned to the original experiment snapshot; gridpico uses its main tip at preparation. Existing snapshots are retained rather than updated automatically; record their commit IDs. To refresh, stop the container and deliberately replace the relevant snapshot. Add other public HTTPS repositories to the manifest as required. No host personal directory is mounted.

## Status

Provisioning source only; USB hotplug and debug tools have not been tested on the server. No image built, no container started, no login performed, no remote-control session paired and no worktree/agent created by this commit.
