# Linux image for running the C program and its tests under Valgrind
# (Valgrind does not run on macOS on Apple Silicon).
FROM debian:bookworm

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential cmake pkg-config \
        libcairo2-dev libpng-dev libjpeg-dev tk8.6-dev \
        python3 python3-venv python3-tk python3-dbg \
        valgrind xvfb xauth fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
# Debian names the pkg-config file tk8.6.pc, CMakeLists.txt asks for tk
RUN cd /usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)/pkgconfig && ln -s tk8.6.pc tk.pc && ln -s tcl8.6.pc tcl.pc

COPY tests/requirements.txt /tmp/requirements.txt
RUN python3 -m venv /venv && /venv/bin/pip install --no-cache-dir -r /tmp/requirements.txt

WORKDIR /src
