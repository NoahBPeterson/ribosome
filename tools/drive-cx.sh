#!/bin/zsh
# drive-cx.sh: tools/drive.sh's test drives on this Mac, in the Steam copy of Spore in a CrossOver bottle.
#   tools/drive-cx.sh install             cmake --install build into the game folder (version.dll, ribosome/)
#   tools/drive-cx.sh run [-d] SCRIPT [secs=300]  (-d: install this build first) start Spore with SCRIPT as
#                                         ribosome\drive.txt, wait for "drive: done" / "drive: FAILED", the game's
#                                         exit or the timeout, and copy ribosome.log and the screenshots into
#                                         work/drive/<script name>/
#   tools/drive-cx.sh mods DIR...         copy mod folders into ribosome/mods/
#   tools/drive-cx.sh live [-d] SCRIPT [secs]  as run, but the game stays up after "drive: done" (a script whose
#                                         first line is `play` leaves the mouse and keys to whoever plays)
#   tools/drive-cx.sh send STEPS [secs=120]  run drive steps (a file, or `-` for stdin) in the running game
#                                         (<home>\drive.request) and print what it logged meanwhile
#   tools/drive-cx.sh stop                close the game and collect the log and screenshots as run does
# Input goes to the game's window as posted messages (src/core/drive.cpp): the drive never moves this Mac's
# cursor or needs Spore in front. The Steam build needs the Steam client running and signed in in the bottle;
# this starts it when it isn't.
# RIBOSOME_CX (default ~/Applications/CrossOver.app), RIBOSOME_BOTTLE (default Steam), RIBOSOME_GAME (spore or ga).
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CX=${RIBOSOME_CX:-$HOME/Applications/CrossOver.app}
W=$CX/Contents/SharedSupport/CrossOver/bin/wine
BOTTLE=${RIBOSOME_BOTTLE:-Steam}
C="$HOME/Library/Application Support/CrossOver/Bottles/$BOTTLE/drive_c"
STEAM="$C/Program Files (x86)/Steam"
# RIBOSOME_GAME=ga: Galactic Adventures, which Steam installs as its own copy of the game in "spore 24720"
if [[ ${RIBOSOME_GAME:-spore} == ga ]]; then GAMEDIR='spore 24720'; BINDIR=SporebinEP1; APPID=24720; else GAMEDIR=Spore; BINDIR=SporeBin; APPID=17390; fi
BIN="$STEAM/steamapps/common/$GAMEDIR/$BINDIR"
EXE="C:\\Program Files (x86)\\Steam\\steamapps\\common\\$GAMEDIR\\$BINDIR\\SporeApp.exe"
HOME_=$BIN/ribosome
LOG=$HOME_/ribosome.log

game_pids() { ps -axo pid=,command= | rg -i 'Sporebin(EP1)?\\SporeApp\.exe' | rg -v ' rg ' | awk '{print $1}'; }
close_game() {  # a running Spore here is always an earlier test
  local p=$(game_pids); [[ -z $p ]] && return
  echo "closing the Spore already running (pid ${p//$'\n'/, })"; kill ${=p} 2>/dev/null
  for i in {1..20}; do [[ -z $(game_pids) ]] && return; sleep 0.5; done; kill -9 ${=$(game_pids)} 2>/dev/null; }
steam_up() {  # start the bottle's Steam client if it isn't running, and wait for it to sign in
  # steam.exe itself (a leftover winewrapper line naming it stays after the client is gone)
  ps -axo command= | rg -q '^C:\\Program Files \(x86\)\\Steam\\steam\.exe' && return 0
  echo "starting Steam in the bottle"
  local since=$(date '+%Y-%m-%d %H:%M:%S')
  ( "$W" --bottle $BOTTLE --cx-app 'C:\Program Files (x86)\Steam\steam.exe' </dev/null >/dev/null 2>&1 & )
  for i in {1..60}; do
    awk -v s="[$since" 'substr($0,1,20) >= s && /\[Logged On/ {f=1} END {exit !f}' "$STEAM/logs/connection_log.txt" && return 0
    sleep 2; done
  echo "Steam did not sign in (log in once by hand: open Steam in the $BOTTLE bottle)"; return 1; }
install() {
  # CrossOver ignores WINEDLLOVERRIDES: the bottle's per-program override loads our version.dll for SporeApp.exe
  # only (the README's "native, then builtin")
  "$W" --bottle $BOTTLE reg add 'HKCU\Software\Wine\AppDefaults\SporeApp.exe\DllOverrides' /v version \
    /t REG_SZ /d native,builtin /f >/dev/null 2>&1 || { echo "can't set the version.dll override"; return 1; }
  cmake --install $ROOT/build --prefix "$BIN" >/dev/null || return 1
  mkdir -p "$HOME_/types" && cp $ROOT/types/ribosome.d.luau "$HOME_/types/" && echo "installed $ROOT/build into $BIN"; }
set_ini() {  # set_ini SECTION KEY VALUE in ribosome.ini (as WritePrivateProfileString would)
  python3 - "$HOME_/ribosome.ini" "$@" <<'EOF'
import sys, os
path, sec, key, val = sys.argv[1:5]
lines = open(path, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(path) else []
out, cur, done, seen = [], None, False, False
for l in lines:
    s = l.strip()
    if s.startswith('[') and s.endswith(']'):
        if cur and cur.lower() == sec.lower() and not done: out.append(f'{key}={val}'); done = True
        cur = s[1:-1]; seen = seen or cur.lower() == sec.lower()
    elif cur and cur.lower() == sec.lower() and '=' in s and s.split('=', 1)[0].strip().lower() == key.lower():
        if not done: out.append(f'{key}={val}'); done = True
        continue
    out.append(l)
if not done:
    if not seen: out.append(f'[{sec}]')
    out.append(f'{key}={val}')
open(path, 'w', encoding='utf-8', newline='\r\n').write('\n'.join(out) + '\n')
EOF
}

case $1 in
  install) close_game; install ;;
  mods) shift; for d in "$@"; do cp -R $d "$HOME_/mods/" || exit 1; echo "copied ${d:t}"; done ;;
  send)
    [[ -z $(game_pids) ]] && { echo "Spore isn't running"; exit 1; }
    from=$(wc -l < "$LOG"); f=$2; secs=${3:-120}
    [[ $f == - ]] && { f=$(mktemp); cat > $f; }
    cp $f "$HOME_/drive.request.tmp" && mv -f "$HOME_/drive.request.tmp" "$HOME_/drive.request"
    t0=$SECONDS; end=timeout
    while (( SECONDS - t0 < secs )); do
      sleep 1
      [[ -z $(game_pids) ]] && { end=exited; break; }
      tail -n +$((from + 1)) "$LOG" | rg -q 'drive: request (done|FAILED)' && { end=done; break; }
    done
    tail -n +$((from + 1)) "$LOG" | rg -v 'perf:|ui-test: tick' | cut -c1-220
    echo "END $end" ;;
  stop)
    close_game; res=$ROOT/work/drive/live; rm -rf $res; mkdir -p $res; rm -f "$HOME_/drive.txt"
    for f in "$LOG" "$LOG.1" "$HOME_/drive/"*.png(N); do [[ -f $f ]] && cp "$f" $res/; done; echo "$res:"; ls $res ;;
  run|live)
    live=0; [[ $1 == live ]] && live=1
    shift; dep=0; [[ $1 == -d ]] && { dep=1; shift; }
    [[ -f $1 ]] || { sed -n 2,10p $0; exit 2; }
    name=${1:t:r}; res=$ROOT/work/drive/$name; secs=${2:-300}
    close_game
    (( dep )) && { install || exit 1; }
    steam_up || exit 1
    mkdir -p "$HOME_/drive"; rm -f "$HOME_/drive/"*.png(N)
    cp $1 "$HOME_/drive.txt"; rm -f "$HOME_/drive.request"
    while read -r l; do
      [[ $l =~ '^[[:space:]]*ini[[:space:]]+([^[:space:]]+)[[:space:]]+([^[:space:]]+)[[:space:]]+(.*[^[:space:]])' ]] &&
        { set_ini $match[1] $match[2] $match[3]; echo "ribosome.ini: [$match[1]] $match[2]=$match[3]"; }
    done < $1
    # the game rotates the log only once Ribosome starts: move it now, or the last run's "drive: done" ends this one
    [[ -f $LOG ]] && mv -f "$LOG" "$LOG.1"
    wl=$ROOT/work/drive/wine.log; mkdir -p $ROOT/work/drive
    if [[ -f "$BIN/steam_appid.txt" ]]; then  # the game can start on its own
      ( cd "$BIN" && "$W" --bottle $BOTTLE --cx-app "$EXE" ${=RIBOSOME_ARGS} </dev/null >$wl 2>&1 ) &
    else  # as a player starts it: through Steam (SteamStub otherwise exits to have Steam start it)
      ( "$W" --bottle $BOTTLE --cx-app 'C:\Program Files (x86)\Steam\steam.exe' -applaunch $APPID ${=RIBOSOME_ARGS} </dev/null >$wl 2>&1 ) &
    fi
    launcher=$!
    for i in {1..60}; do [[ -n $(game_pids) ]] && break; sleep 0.5; done
    [[ -z $(game_pids) ]] && { echo "END FAILED: Spore did not start (wine output: $wl)"; rm -f "$HOME_/drive.txt"; exit 1; }
    echo "Spore started, pid $(game_pids | head -1)"
    end=timeout; t0=$SECONDS
    while (( SECONDS - t0 < secs )); do
      sleep 1
      [[ -z $(game_pids) ]] && { sleep 0.5; end=exited; }
      if [[ -f $LOG ]]; then
        rg -q 'drive: FAILED' "$LOG" && { end=failed; break; }
        rg -q 'drive: done' "$LOG" && { end=done; break; }
      fi
      [[ $end == exited ]] && break
    done
    (( live )) && [[ $end == done ]] && { echo "END done; Spore stays up (send, stop)"; exit 0; }
    sleep 2
    [[ -n $(game_pids) ]] && { [[ $end != done ]] && echo "stopping Spore: $end"; close_game >/dev/null; }
    wait $launcher 2>/dev/null
    rm -f "$HOME_/drive.txt"
    rm -rf $res; mkdir -p $res
    for f in "$LOG" "$LOG.1" "$HOME_/settings.luau" "$HOME_/drive/"*.png(N); do [[ -f $f ]] && cp "$f" $res/; done
    echo "END $end"; echo "$res:"; ls $res
    rg -a '  (drive|app mode|movie|movies):|error' $res/ribosome.log | cut -c1-200 ;;
  *) sed -n 2,10p $0 ;;
esac
