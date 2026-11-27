#!/bin/zsh
# drive.sh: test Ribosome in the game on the Windows test machine, without anyone at its keyboard.
#   tools/drive.sh deploy                 copy build/ribosome.dll, data/ and types/ there (the old dll is kept as
#                                         ribosome.dll.prev); closes Spore first
#   tools/drive.sh run [-d] SCRIPT [secs=300]  (-d: deploy this build first, in the same logins) start Spore with SCRIPT as ribosome\drive.txt (src/core/drive.cpp lists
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
w() {  # retried only when the login itself fails: the command may not be safe to repeat
  local r rc; for i in 1 2 3 4 5 6; do
    r=$(sshpass -f $PWF ssh $OPTS $H "$1" 2>&1); rc=$?
    [[ $rc -eq 0 || ( $r != *"Permission denied"* && $r != *"Connection "* && $r != *"timed out"* ) ]] && break
    sleep $((i * 10)); done
  print -r -- "$r" | LC_ALL=C tr -d '\r' | rg -v '^ssh_askpass'; return $rc; }
put() { for i in 1 2 3 4 5 6; do sshpass -f $PWF scp -q $OPTS "$@" 2>/dev/null && return 0; sleep $((i * 10)); done; echo "scp failed"; return 1; }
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
    w "taskkill /f /im SporeApp.exe >nul 2>&1 & ping -n 3 127.0.0.1 >nul & cd /d \"$BIN\\ribosome\" && move /y ribosome.dll ribosome.dll.prev >nul && move /y ribosome.dll.new ribosome.dll >nul && echo deployed"
    rm -rf $st ;;
  mods)
    shift; st=$(mktemp -d -t drive)
    for d in "$@"; do cp -R $d $st/ || exit 1; done
    tarput $st "$BIN\\ribosome\\mods"; rm -rf $st ;;
  run)  # three logins: the script up, the run, the results down
    shift; dep=0; [[ $1 == -d ]] && { dep=1; shift; }; set -- run "$@"
    [[ -f $2 ]] || { sed -n 2,13p $0; exit 2; }
    name=${2:t:r}; res=$ROOT/work/drive/$name; secs=${3:-300}
    st=$(mktemp -d -t drive); t=$st.tar; cp $2 $st/drive.txt; cp $ROOT/tools/drive/run.ps1 $st/
    (( dep )) && cp $ROOT/build/ribosome.dll $ROOT/data/functions.tsv $ROOT/types/ribosome.d.luau $st/
    (cd $st && COPYFILE_DISABLE=1 tar -cf $t .) && put $t "$H:$BINF/ribosome/drive.tar" || exit 1; rm -rf $st $t
    w "mkdir \"$BIN\\ribosome\\drive\" 2>nul & cd /d \"$BIN\\ribosome\\drive\" && tar -xf ..\\drive.tar && del ..\\drive.tar && powershell -NoProfile -ExecutionPolicy Bypass -File run.ps1 -Bin \"$BIN\" -Timeout $secs"
    rm -rf $res; mkdir -p $ROOT/work/drive; put -r "$H:$BINF/ribosome/drive/out" $res
    echo "$res:"; ls $res
    rg -a '  (drive|app mode|movie|movies):|error' $res/ribosome.log | cut -c1-200 ;;
  *) sed -n 2,13p $0 ;;
esac
