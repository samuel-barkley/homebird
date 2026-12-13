#!/usr/bin/env bash

# Builds a Homebird release on Linux and packages it as an RPM (Fedora) or a DEB (Ubuntu). It runs as root inside a
# bare distribution container, with the source tree mounted at its working directory; see
# .github/workflows/homebird-release.yml.
#
# Usage: build-linux-release.sh VERSION PACKAGE_FORMAT BUILD_DEADLINE
# PACKAGE_FORMAT is RPM or DEB. BUILD_DEADLINE is the Unix time by which compiling must stop. The packages end up in
# Build/packages.
#
# If the build reaches the deadline it stops with exit code 124 and leaves the ccache and vcpkg caches in place, so that
# the workflow can save them and a re-run carries on from where this one stopped.

set -euo pipefail

if [ "$#" -ne 3 ]; then
    echo "Usage: $0 VERSION PACKAGE_FORMAT BUILD_DEADLINE" >&2
    exit 1
fi

version=$1
package_format=$2
build_deadline=$3

source_dir=$(pwd)
export LADYBIRD_SOURCE_DIR="${source_dir}"
export CCACHE_DIR="${source_dir}/.ccache"
export CCACHE_MAXSIZE=8G
export CCACHE_COMPILERCHECK="%compiler% -v"

# The prepared build image (Meta/Homebird/fedora-builder.Dockerfile) already has them.
if [ -z "${SKIP_BUILD_DEPENDENCIES:-}" ]; then
    ./Meta/Docker/ci/install-build-dependencies.sh

    # shellcheck source=/dev/null
    . /etc/os-release
    case "${ID}" in
        fedora) dnf install -y --setopt=install_weak_deps=False ccache ;;
        ubuntu) apt-get install -y --no-install-recommends ccache ;;
    esac
fi

# The source tree belongs to the runner's user, not to root.
git config --global --add safe.directory '*'

export RUSTUP_HOME=/opt/rustup
export CARGO_HOME=/opt/cargo
export PATH="${CARGO_HOME}/bin:${PATH}"

python_bin=$(python3 Meta/Utils/python_environment.py --print-bin)
export PATH="${python_bin}:${PATH}"
python=$(command -v python3)

for manifest in Cargo.toml Libraries/LibJS/Flap/Cargo.toml; do
    if [ -f "${manifest}" ]; then
        cargo fetch --locked --manifest-path "${manifest}"
    fi
done

if [ "$(uname -m)" = aarch64 ]; then
    export VCPKG_FORCE_SYSTEM_BINARIES=1
fi
./Meta/ladybird.py vcpkg --preset Distribution

export CC=clang
export CXX=clang++

# Update checks and Sparkle would look for Ladybird's releases and offer to replace Homebird with Ladybird.
cmake --preset Distribution -B Build \
    -DLADYBIRD_BASELINE_CPU_TARGET=ON \
    -DLADYBIRD_ENABLE_UPDATE_CHECK=OFF \
    -DBUILD_TESTING=OFF \
    "-DPython3_EXECUTABLE=${python}" \
    -DCMAKE_C_COMPILER=clang \
    -DCMAKE_CXX_COMPILER=clang++ \
    "-DLADYBIRD_VERSION=${version}"

ccache --zero-stats || true
build_seconds=$((build_deadline - $(date +%s)))
if [ "${build_seconds}" -lt 60 ]; then
    build_seconds=60
fi
echo "Compiling for at most $((build_seconds / 60)) minutes."
status=0
timeout --signal=INT "${build_seconds}" cmake --build Build || status=$?
ccache --show-stats || true
if [ "${status}" -ne 0 ]; then
    if [ "${status}" -eq 124 ]; then
        echo "::error::The build ran out of time. Re-run the failed job: it resumes from the saved compiler cache."
    fi
    exit "${status}"
fi

cd Build
cpack -G "${package_format}" -B packages \
    -D CPACK_COMPONENTS_ALL="ladybird_Runtime;ladybird_SystemIntegration;ladybird_SystemSymbols"
ls -l packages
