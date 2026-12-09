FROM ubuntu:26.04 as builder

ENV DEBIAN_FRONTEND=noninteractive
RUN apt update && apt install -y --no-install-recommends \
    locales \
    ca-certificates \
    git \
    build-essential \
    pkg-config \
    cmake \
    libfuse3-dev \
    libwebsockets-dev \
    libgtest-dev \
    libgmock-dev \
    clang-tidy \
    valgrind

FROM builder as devcontainer

ENV DEBIAN_FRONTEND=noninteractive
RUN apt update && apt install -y --no-install-recommends \
    openssh-client \
    gnupg2

FROM builder as buildrun

COPY . /src/webfuse
# workaround:
#   remote build directory, since --exclude is not available yet
#   .dockerignore is not suitable since we want build directory be present in DevContainer
RUN rm -rf /src/webfuse/build

WORKDIR /src/webfuse
RUN cmake -B build -DCMAKE_BUILD_TYPE=Release -DWITHOUT_TEST=ON -DWITHOUT_CLANG_TIDY=ON
RUN cmake --build build
RUN DESTDIR=out cmake --install build

FROM scratch as build

COPY --from=buildrun /src/webfuse/out /