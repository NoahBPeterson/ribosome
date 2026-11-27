#!/bin/zsh
# drive.sh: test Ribosome in the game on the Windows test machine, without anyone at its keyboard.
#   tools/drive.sh deploy                 copy build/ribosome.dll, data/ and types/ there (the old dll is kept as
#                                         ribosome.dll.prev); refuses while Spore is running
#   tools/drive.sh run SCRIPT [secs=300]  start Spore with SCRIPT as ribosome\drive.txt (src/core/drive.cpp lists
#                                         the steps), wait for it to finish, and copy ribosome.log, ribosome.log.1
#                                         and the screenshots into work/drive/<script name>/
#   tools/drive.sh mods DIR...            copy mod folders (examples/hotkey-test, ...) into ribosome\mods\
# RIBOSOME_HOST (default noah@100.84.111.92), RIBOSOME_PWFILE (default ~/.config/mb-winpass; a file holding the
# password, never in the repo), RIBOSOME_BIN (default D:\GOG\SPORE\SporebinEP1, the folder with SporeApp.exe).
# Each run starts the game through a one-shot scheduled task named ribosome-drive, deleted right after it runs.
ROOT=$(cd "$(dirname "$0")/.." && pwd)
H=${RIBOSOME_HOST:-noah@100.84.111.92}
PWF=${RIBOSOME_PWFILE:-$HOME/.config/mb-winpass}
BIN=${RIBOSOME_BIN:-'D:\GOG\SPORE\SporebinEP1'}
BINF=${BIN//\\//}
OPTS=(-o StrictHostKeyChecking=no -o ConnectTimeout=15)
# the host refuses some logins in quick succession: retry
w() { for i in 1 2 3 4 5; do out=$(sshpass -f $PWF ssh $OPTS $H "$1" 2>&1) && { print -r -- "$out" | LC_ALL=C tr -d '\r'; return 0; }; [[ $out == *REFUSED* || $out == *END* ]] && { print -r -- "$out" | LC_ALL=C tr -d '\r'; return 1; }; sleep 4; done; echo "ssh failed: $out"; return 1; }
put() { for i in 1 2 3 4 5; do sshpass -f $PWF scp -q $OPTS "$@" && return 0; sleep 4; done; return 1; }
tarput() {  # tarput DIR REMOTE_DIR: DIR's contents into REMOTE_DIR, one copy and one login
  local t=$(mktemp -t drive).tar
  (cd $1 && COPYFILE_DISABLE=1 tar -cf $t .) && put $t "$H:$BINF/ribosome/drive.tar" &&
    w "cd /d \"$2\" && tar -xf \"$BIN\\ribosome\\drive.tar\" && del \"$BIN\\ribosome\\drive.tar\" && echo copied"
  rm -f $t
}
case $1 in
  deploy)
    st=$(mktemp -d -t drive)
    cp $ROOT/build/ribosome.dll $st/ribosome.dll.new && mkdir -p $st/data $st/types &&
      cp $ROOT/data/functions.tsv $st/data/ && cp $ROOT/types/ribosome.d.luau $st/types/ || exit 1
    tarput $st "$BIN\\ribosome" >/dev/null || exit 1
    w "tasklist /fi \"imagename eq SporeApp.exe\" | find /i \"SporeApp\" >nul && (echo REFUSED: Spore is running & del \"$BIN\\ribosome\\ribosome.dll.new\") || (cd /d \"$BIN\\ribosome\" && move /y ribosome.dll ribosome.dll.prev >nul && move /y ribosome.dll.new ribosome.dll >nul && echo deployed)"
    rm -rf $st ;;
  mods)
    shift; st=$(mktemp -d -t drive)
    for d in "$@"; do cp -R $d $st/ || exit 1; done
    tarput $st "$BIN\\ribosome\\mods"; rm -rf $st ;;
  run)
    [[ -f $2 ]] || { sed -n 2,13p $0; exit 2; }
    name=${2:t:r}; out=$ROOT/work/drive/$name; secs=${3:-300}
    st=$(mktemp -d -t drive); cp $2 $st/drive.txt; cp $ROOT/tools/drive/run.ps1 $st/
    w "mkdir \"$BIN\\ribosome\\drive\" 2>nul & echo ok" >/dev/null
    tarput $st "$BIN\\ribosome\\drive" >/dev/null || exit 1; rm -rf $st
    w "powershell -NoProfile -ExecutionPolicy Bypass -File \"$BIN\\ribosome\\drive\\run.ps1\" -Bin \"$BIN\" -Timeout $secs"
    rm -rf $out; mkdir -p $out
    sshpass -f $PWF scp -q $OPTS "$H:$BINF/ribosome/ribosome.log" "$H:$BINF/ribosome/ribosome.log.1" $out/ 2>/dev/null
    sshpass -f $PWF scp -q $OPTS "$H:$BINF/ribosome/drive/*.png" $out/ 2>/dev/null
    echo "$out:"; ls $out
    rg -a '  (drive|app mode|movie|movies):|error' $out/ribosome.log | cut -c1-200 ;;
  *) sed -n 2,13p $0 ;;
esac
