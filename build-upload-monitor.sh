#!/bin/bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Only target for now is the T-Deck; --tdeck (the default) selects it. To add a
# board: add its [env:*] to platformio.ini, an ENV_NAME var below, a --flag case
# in the arg loop, and a line in show_usage (also wire it into release.sh /
# test-all-hardware.sh).
TDECK_ENV_NAME="tdeck"
ENV_NAME="$TDECK_ENV_NAME"  # default target
ERASE_FIRST=false
FULLCLEAN=false

has_env() {
	local env_name="$1"
	grep -q "^\[env:${env_name}\]" platformio.ini
}

select_env_or_exit() {
	local env_name="$1"
	local not_found_msg="$2"

	if has_env "$env_name"; then
		ENV_NAME="$env_name"
		return
	fi

	echo "$not_found_msg"
	exit 1
}

show_usage() {
	echo "Usage: $0 [--tdeck|-t] [--erase|-E] [--fullclean|-F] [--help|-h]"
	echo "  --tdeck, -t      Build for the LilyGo T-Deck ($TDECK_ENV_NAME) [default]"
	echo "  --erase, -E      Erase device flash before build/upload"
	echo "  --fullclean, -F  Run PlatformIO fullclean before upload"
}

run_pio_target() {
	local target="$1"
	local label="$2"
	echo "[PIO] $label ($ENV_NAME)..."
	pio run -e "$ENV_NAME" -t "$target"
}

format_duration() {
	local total_seconds="$1"
	local hours=$((total_seconds / 3600))
	local minutes=$(((total_seconds % 3600) / 60))
	local seconds=$((total_seconds % 60))

	if [ "$hours" -gt 0 ]; then
		printf "%dh %02dm %02ds" "$hours" "$minutes" "$seconds"
	else
		printf "%dm %02ds" "$minutes" "$seconds"
	fi
}

if ! command -v pio >/dev/null 2>&1; then
	echo "PlatformIO CLI not found: install it or run from an environment that provides 'pio'."
	exit 1
fi

for arg in "$@"; do
	case "$arg" in
		--tdeck|-t)
			select_env_or_exit "$TDECK_ENV_NAME" "Environment '$TDECK_ENV_NAME' not found in platformio.ini"
			;;
		--erase|-E)     ERASE_FIRST=true ;;
		--fullclean|-F) FULLCLEAN=true ;;
		--help|-h)      show_usage; exit 0 ;;
		*)
			echo "Unknown argument: $arg"
			show_usage
			exit 1
			;;
	esac
done

if ! has_env "$ENV_NAME"; then
	echo "Environment '$ENV_NAME' not found in platformio.ini"
	exit 1
fi

if [ "$ERASE_FIRST" = true ]; then
	run_pio_target "erase" "Erasing device flash"
fi

BUILD_START_TS="$(date +%s)"
if [ "$FULLCLEAN" = true ]; then
	run_pio_target "fullclean" "Full clean"
fi
run_pio_target "upload" "Upload"
BUILD_END_TS="$(date +%s)"
BUILD_ELAPSED_SECS=$((BUILD_END_TS - BUILD_START_TS))
echo "[PIO] Build completed in $(format_duration "$BUILD_ELAPSED_SECS")."
run_pio_target "monitor" "Monitor"
