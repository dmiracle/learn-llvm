# Source this to put the Homebrew LLVM/MLIR tools on your PATH:
#     source env.sh
#
# Prerequisite: `brew install llvm` (see 00-setup/README.md — installing it is
# part of the course). Homebrew's llvm is "keg-only" — it is NOT linked into
# /opt/homebrew/bin, to avoid shadowing Apple's clang. So we add it explicitly,
# for the current shell only. Re-run `source env.sh` in each new terminal.
if ! brew list --versions llvm >/dev/null 2>&1; then
  echo "llvm is not installed. Run: brew install llvm   (see 00-setup/README.md)" >&2
  return 1 2>/dev/null || exit 1
fi
export LLVM_DIR="$(brew --prefix llvm)"
export PATH="$LLVM_DIR/bin:$PATH"
echo "Using LLVM at: $LLVM_DIR  ($(llvm-config --version))"
