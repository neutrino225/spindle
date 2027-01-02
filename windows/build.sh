#!/bin/bash
# Builds build/Spindle-Setup.exe, and the app by itself in build/Spindle/. Works on a Mac or Linux with Docker, or anywhere with MinGW-w64.
#   ./windows/build.sh         the app
#   ./windows/build.sh test    the tests, on this computer
# VERSION=1.2.3 sets the version.
set -euo pipefail; cd "$(dirname "$0")"; V=${VERSION:-1.6.1}; B=build; CORE="basics json music lyrics scene lyricsart songdisplay levels needle canvas updates pack whole record noteart"; APP="win pictures post web updater icons media ear crackle stage desktop menu"; SETUP="install look"
[[ $V =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "VERSION must look like 1.2.3"; exit 1; }
mkdir -p $B
all() { local f=0 p; for p in "$@"; do wait "$p" || f=1; done; return $f; }

if [[ ${1:-} == test ]]; then
  O=$B/host; mkdir -p $O; P=(); X=${CXX:-c++}
  for f in $CORE; do $X -std=c++20 -O2 -Wall -Wextra -c src/core/$f.cpp -o $O/$f.o & P+=($!); done
  $X -std=c++20 -O2 -Wall -Wextra -c tests/tests.cpp -o $O/tests.o & P+=($!)
  $X -std=c++20 -O2 -Wall -Wextra -c tests/compare.cpp -o $O/compare.o & P+=($!); all "${P[@]}"
  C=(); for f in $CORE; do C+=($O/$f.o); done
  $X "${C[@]}" $O/tests.o -o $O/tests -lz -pthread; $X "${C[@]}" $O/compare.o -o $O/compare -lz -pthread; python3 -I tools/pack.py - ../app/Tests/Fixtures $O/fixtures.pack; exec $O/tests .. "${@:2}"
fi

T=x86_64-w64-mingw32
if ! command -v $T-g++-posix >/dev/null; then
  I=${SPINDLE_BUILD_IMAGE:-spindle-windows-build}
  docker image inspect "$I" >/dev/null 2>&1 || docker build -t "$I" - < Dockerfile
  # shellcheck disable=SC2016
  docker run --rm --network none -u "$(id -u):$(id -g)" -e VERSION="$V" -v "$PWD/..:/src" "$I" /src/windows/build.sh
  exit
fi
O=$B/win; mkdir -p $O; P=()
# No paths of this computer, no debug details, and only the parts that are used.
F="-std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unknown-pragmas -Wno-cast-function-type -Wno-array-bounds -ffunction-sections -fdata-sections -fno-ident -s -municode -DUNICODE -D_UNICODE"; F+=" -DVERSION=\"$V\""
for f in $CORE; do $T-g++-posix $F -c src/core/$f.cpp -o $O/$f.o & P+=($!); done
for f in $APP main; do $T-g++-posix $F -c src/app/$f.cpp -o $O/$f.o & P+=($!); done
for f in $SETUP setup; do $T-g++-posix $F -c src/setup/$f.cpp -o $O/$f.o & P+=($!); done
for f in tests probe; do $T-g++-posix $F -c tests/$f.cpp -o $O/$f.o & P+=($!); done
res() { $T-windres -c 65001 -DVERSION_NUMBERS="${V//./,},0" -DVERSION_TEXT="\\\"$V\\\"" -D$2 -DFILE_NAME="\\\"$3\\\"" res/spindle.rc -O coff -o $O/$1.res; }
res spindle APP_TITLE Spindle.exe & P+=($!); res setup SETUP_TITLE Spindle-Setup.exe & P+=($!); all "${P[@]}"
C=(); for f in $CORE $APP; do C+=($O/$f.o); done; P=()
L="-static -Wl,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va,--no-insert-timestamp -ldcomp -ld3d11 -ldxgi -ldxguid -ldwmapi -lwtsapi32 -lwindowscodecs -lruntimeobject -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid -lgdi32 -ladvapi32 -lwinhttp -lwinmm -lbcrypt -luxtheme"
$T-g++-posix $F -mwindows "${C[@]}" $O/main.o $O/spindle.res -o $O/Spindle.exe $L -Wl,-Map=$O/Spindle.map & P+=($!)
$T-g++-posix $F -mwindows "${C[@]}" $O/install.o $O/look.o $O/setup.o $O/setup.res -o $O/setup.exe $L & P+=($!)
$T-g++-posix $F -mconsole "${C[@]}" $O/probe.o $O/look.o $O/spindle.res -o $O/probe.exe $L & P+=($!)
$T-g++-posix ${F/-municode/} -mconsole "${C[@]}" $O/tests.o -o $O/tests.exe $L & P+=($!)
all "${P[@]}"

# A call that leaves the program is one the compiler believed could never happen. It would crash, so stop here.
for e in Spindle setup probe tests; do
  N=$($T-objdump -d --no-show-raw-insn $O/$e.exe | awk '/(call|jmp) +0x[0-9a-f]+$/ && $NF !~ /^0x14/' | wc -l)
  [[ $N -eq 0 ]] || { echo "$e.exe has $N broken calls"; exit 1; }
done

D=$B/Spindle; rm -rf $D; mkdir -p $D; cp $O/Spindle.exe $D/; cp -R ../app/Sources/Spindle/Resources $D/Scenes; cp ../LICENSE $D/Licence.txt; find $D -name .DS_Store -delete
python3 -I tools/pack.py $O/setup.exe $D $B/Spindle-Setup.exe
ls -l $D/Spindle.exe $O/setup.exe $B/Spindle-Setup.exe | awk '{print $5, $NF}'
