FROM node:22-bookworm-slim
ARG DEBIAN_FRONTEND=noninteractive
ARG EMSDK_VERSION=3.1.64
ARG PICO_SDK_VERSION=2.1.1
ARG CODEX_VERSION=latest
ARG PLAYWRIGHT_VERSION=1.51.0
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates git openssh-client curl wget sudo bash tini procps file jq unzip zip rsync util-linux \
    build-essential clang clang-format clang-tidy gdb cmake ninja-build pkg-config \
    gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
    python3 python3-pip python3-venv python3-setuptools \
    pulseaudio pulseaudio-utils alsa-utils libasound2-dev libpulse-dev \
    ffmpeg sox libsox-fmt-all libsndfile1-dev xvfb xauth \
    openocd gdb-multiarch usbutils libusb-1.0-0-dev libudev-dev python3-serial \
    && rm -rf /var/lib/apt/lists/*
RUN usermod -l agent -d /home/agent -m node && groupmod -n agent node \
    && printf 'agent ALL=(ALL) NOPASSWD:ALL\n' > /etc/sudoers.d/agent \
    && chmod 0440 /etc/sudoers.d/agent \
    && mkdir -p /workspace /reference /opt/playwright /opt/lab \
    && chown agent:agent /workspace /home/agent
RUN git clone --depth 1 --branch "$PICO_SDK_VERSION" --recurse-submodules \
    --shallow-submodules https://github.com/raspberrypi/pico-sdk.git /opt/pico-sdk
RUN git clone --depth 1 --branch "$PICO_SDK_VERSION" https://github.com/raspberrypi/picotool.git /tmp/picotool \
    && cmake -S /tmp/picotool -B /tmp/picotool/build -G Ninja -DPICO_SDK_PATH=/opt/pico-sdk -DPICOTOOL_NO_LIBUSB=OFF \
    && cmake --build /tmp/picotool/build --parallel 2 \
    && cmake --install /tmp/picotool/build \
    && picotool version \
    && openocd --version \
    && rm -rf /tmp/picotool
RUN git clone --depth 1 --branch "$EMSDK_VERSION" https://github.com/emscripten-core/emsdk.git /opt/emsdk \
    && /opt/emsdk/emsdk install "$EMSDK_VERSION" \
    && /opt/emsdk/emsdk activate "$EMSDK_VERSION" \
    && test -f /opt/emsdk/.emscripten \
    && chown -R agent:agent /opt/emsdk
ENV PICO_SDK_PATH=/opt/pico-sdk EMSDK=/opt/emsdk EM_CONFIG=/opt/emsdk/.emscripten \
    PLAYWRIGHT_BROWSERS_PATH=/opt/playwright NODE_PATH=/usr/local/lib/node_modules
RUN npm install -g "@openai/codex@$CODEX_VERSION" "playwright@$PLAYWRIGHT_VERSION" \
    && python3 -m venv /opt/browser-venv \
    && /opt/browser-venv/bin/pip install "playwright==$PLAYWRIGHT_VERSION" pyserial==3.5 \
    && playwright install --with-deps chromium \
    && rm -rf /var/lib/apt/lists/*
# Keep system tools ahead of the SDK directories named node and cmake for GNU Make.
ENV PATH=/opt/browser-venv/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:/opt/emsdk:/opt/emsdk/upstream/emscripten \
    HOME=/home/agent CODEX_HOME=/home/agent/.codex XDG_RUNTIME_DIR=/tmp/minimidi-agent-runtime \
    GIT_TERMINAL_PROMPT=0
# Fail the image build if the installed CLI lacks the documented headless commands.
RUN codex --version && codex remote-control start --help && codex remote-control pair --help \
    && codex app-server daemon start --help \
    && git -C /opt/pico-sdk rev-parse HEAD > /opt/lab/pico-sdk-revision
COPY install-hardware-tools.sh /opt/lab/
RUN /opt/lab/install-hardware-tools.sh && rm -rf /var/lib/apt/lists/*
COPY minimidi-dm dm.py /usr/local/bin/
RUN python3 -m venv /opt/minimidi-dm && /opt/minimidi-dm/bin/pip install websockets==17.4
COPY entrypoint.sh lab-worktree agent.toml labs.json /opt/lab/
RUN chmod 755 /opt/lab/entrypoint.sh /opt/lab/lab-worktree \
    && ln -s /opt/lab/lab-worktree /usr/local/bin/lab-worktree
WORKDIR /workspace
ENTRYPOINT ["/usr/bin/tini","-g","--","/opt/lab/entrypoint.sh"]
