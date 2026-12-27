#!/bin/bash
# The endurance test: lets the robot (src/Robot.h) use D4WN, one seed after the other.
#   tools/robot.sh <D4WN> [first seed] [how many] [steps each] [more arguments, e.g. only=song plugins=/folder/with/vst3s]
# Every run has a home folder of its own, so no song or setting of yours is touched. No browser, no file dialog, no
# Discord. Sound: ROBOT_SOUND=pulse plays in real time into nothing (needs a running pulseaudio), else ALSA's null.
# Best with a build that checks memory (-fsanitize=address). Exit code: how many runs went wrong.
APP=$(readlink -f "$1"); FIRST=${2:-1}; COUNT=${3:-5}; STEPS=${4:-1500}; shift 4 2>/dev/null || shift $#
OUT=${ROBOT_OUT:-/tmp/robot}; mkdir -p "$OUT"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:handle_abort=1:symbolize=1:detect_odr_violation=0:alloc_dealloc_mismatch=0:allocator_may_return_null=1}
# (no signal handler from D4WN in between: the memory checker's report has file and line)
bad=0
for ((seed = FIRST; seed < FIRST + COUNT; ++seed)); do
    D=$OUT/$seed; rm -rf "$D"; mkdir -p "$D/home/Documents" "$D/home/Desktop" "$D/bin"
    for b in xdg-open zenity kdialog firefox google-chrome x-www-browser; do printf '#!/bin/sh\nexit %s\n' "$([ "$b" = zenity ] || [ "$b" = kdialog ] && echo 1 || echo 0)" > "$D/bin/$b"; chmod +x "$D/bin/$b"; done
    if [ "$ROBOT_SOUND" = pulse ]; then printf 'pcm.!default { type pulse }\nctl.!default { type pulse }\n'; else printf 'pcm.!default { type null }\n'; fi > "$D/home/.asoundrc"
    t0=$SECONDS
    (cd "$D" && HOME=$D/home XDG_CONFIG_HOME=$D/home/.config XDG_DATA_HOME=$D/home/.local PATH=$D/bin:$PATH D4WN_NO_GL=1 \
        timeout -k 10 "${ROBOT_LIMIT:-3000}" xvfb-run -a -s "-screen 0 1600x1000x24" "$APP" --robot "seed=$seed" "steps=$STEPS" quiet "$@" > out.txt 2>&1)
    code=$?
    if [ $code -ne 0 ] || [ -f "$D/home/Documents/D4WN/crash.txt" ] || ! grep -q 'robot, seed .* mistakes' "$D/out.txt"; then
        bad=$((bad + 1))
        echo "== seed $seed: WRONG (exit $code, $((SECONDS - t0)) s)"
        grep -E 'robot, seed|ERROR: Addr|runtime error|terminate called|Assertion' "$D/out.txt" | head -5
        grep -E '^ +#[0-9]+ ' "$D/out.txt" | grep -vE '/juce_(events|core)/|__asan|libc\.so' | head -${ROBOT_FRAMES:-14} | sed 's/ (BuildId.*//' | cut -c1-230
        # D4WN's own crash note has addresses only: the file and line of each (needs a build with line tables)
        if [ -f "$D/home/Documents/D4WN/crash.txt" ] && SYM=$(command -v llvm-symbolizer || command -v llvm-symbolizer-18); then
            grep "^$APP(" "$D/home/Documents/D4WN/crash.txt" | grep -o '(+0x[0-9a-f]*)' | tr -d '(+)' | awk 'NR > 4' | head -${ROBOT_FRAMES:-14} |
                "$SYM" --obj="$APP" --functions=short --inlines --output-style=GNU 2> /dev/null | paste -d' ' - - | sed "s#$PWD/##; s/^/   at /" | cut -c1-200 | head -30
        fi
        echo "   the last steps:"; tail -6 "$D/robot.log" | sed 's/^/   /' | cut -c1-200
    else
        echo "== seed $seed: ok ($((SECONDS - t0)) s) $(grep -o 'robot, seed.* mistakes.*' "$D/out.txt" | tail -1)"
        [ -n "$ROBOT_KEEP" ] || rm -rf "$D"
    fi
done
exit $bad
