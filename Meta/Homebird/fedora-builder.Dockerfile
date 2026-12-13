# The image that the Homebird release builds Fedora packages in. It holds the build dependencies, so that a release
# doesn't install them again; see .github/workflows/homebird-release.yml.

FROM docker.io/library/fedora:44

COPY Meta/Docker/ci/install-build-dependencies.sh Meta/Docker/ci/Dockerfile /deps/Meta/Docker/ci/
COPY rust-toolchain.toml /deps/

RUN /deps/Meta/Docker/ci/install-build-dependencies.sh \
    && dnf install -y --setopt=install_weak_deps=False ccache \
    && dnf clean all \
    && rm -rf /deps

ENV RUSTUP_HOME=/opt/rustup CARGO_HOME=/opt/cargo PATH=/opt/cargo/bin:$PATH
