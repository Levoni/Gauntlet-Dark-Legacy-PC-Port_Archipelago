#!/usr/bin/env bash
# Install clang-tidy (and the clang beside it, which the lint cache uses to scan
# dependencies) from apt.llvm.org on Ubuntu, and point scripts/lint.py at it.
#
#     scripts/checks/install-llvm.sh 23
#
# The distribution's own clang-tidy trails the LLVM developers use locally, and
# each release adds checks to the families .clang-tidy enables; CI installs the
# version named in .github/workflows/ci.yml (LLVM_VERSION) instead. The archive
# key is checked against the fingerprint apt.llvm.org publishes before it is
# trusted. In GitHub Actions, CLANG_TIDY is exported to the following steps.
set -euo pipefail

version="${1:?usage: install-llvm.sh <LLVM major version>}"
case "$version" in
  ''|*[!0-9]*) echo "install-llvm.sh: not a major version: $version" >&2; exit 2 ;;
esac

fingerprint="6084F3CF814B57C1CF12EFD515CF4D18AF4F7421"
codename="$(. /etc/os-release && echo "${VERSION_CODENAME:?}")"
key="$(mktemp)"
trap 'rm -f "$key"' EXIT

wget -qO "$key" https://apt.llvm.org/llvm-snapshot.gpg.key
if ! gpg --show-keys --with-colons "$key" | grep -q "^fpr:::::::::${fingerprint}:"; then
  echo "install-llvm.sh: apt.llvm.org key does not match fingerprint ${fingerprint}" >&2
  exit 1
fi
sudo install -m 0644 "$key" /etc/apt/trusted.gpg.d/apt.llvm.org.asc
echo "deb http://apt.llvm.org/${codename}/ llvm-toolchain-${codename}-${version} main" |
  sudo tee "/etc/apt/sources.list.d/llvm-${version}.list" >/dev/null
sudo apt-get update -qq
sudo apt-get install -y -qq "clang-tidy-${version}" "clang-${version}"

tidy="/usr/bin/clang-tidy-${version}"
"$tidy" --version
if [ -n "${GITHUB_ENV:-}" ]; then
  echo "CLANG_TIDY=${tidy}" >> "$GITHUB_ENV"
fi
