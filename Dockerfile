# Build environment from the original KurohaXR README ("Building" section),
# packaged as a container so it also works on macOS / Apple Silicon.
FROM --platform=linux/amd64 ubuntu:24.04

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        clang-18 lld-18 llvm-18 llvm-18-dev make python3 wget curl unzip ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# The SDK as of its commit dfcd88c5, the first that knows firmware 14.42. No release of it has that yet
# (v0.50 stops at 14.22), so this is the copy the ps5-opengl project builds with.
RUN wget -q -O /tmp/sdk.zip \
        https://github.com/leolobato/ps5-opengl/releases/download/build-inputs/ps5-payload-sdk-master-dfcd88c5.zip \
 && echo "523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77  /tmp/sdk.zip" | sha256sum -c \
 && unzip -q -d /opt /tmp/sdk.zip \
 && rm /tmp/sdk.zip

ENV LLVM_CONFIG=/usr/bin/llvm-config-18 \
    PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk

WORKDIR /work
