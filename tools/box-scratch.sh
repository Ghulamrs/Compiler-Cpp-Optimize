# box-scratch.sh - sourced by the tools that run something on the Windows or the Linux box. One folder per run
# there, named for the tree, the tool and the time, OWNER.txt inside saying whose it is; everything the run puts
# on the box goes in it, and it goes when the run ends, pass or fail. All of them are made in GRIDE1-Claude, the
# one folder on each box for this tree's work, which no other project uses.
#
#   box_open <tool>    makes it on $WINDOWS: $BOX with backslashes for cmd, $BOXF with forward ones for scp
#   box_close          removes it; one that will not go is named on stderr. KEEP_BOX=1 keeps it, and says so
#   box_kept <why>     says that it stays, and how to remove it
#
#   lin_open, lin_close: the same on $LINUX, with $LBOX a path from its home folder
#
# BOX_HOME and LIN_HOME name another place to make them in.
BOXWORK=${BOX_HOME:-'C:\Users\buildingRide\GRIDE1-Claude'}
LINWORK=${LIN_HOME:-GRIDE1-Claude}
BOX=""; BOXF=""; LBOX=""

box_ssh() { ssh -o BatchMode=yes -o ConnectTimeout=10 "$WINDOWS" "$@" < /dev/null; }

lin_ssh() { ssh -i "$KEY" -o BatchMode=yes -o ConnectTimeout=10 "$LINUX" "$@"; }

# box_kind <tool>: the tree's name, C++Optimize as CppOptimize, and the tool's
box_kind() { printf '%s-%s' "$(basename "$ROOT" | sed 's/+/p/g; s/[^A-Za-z0-9]/-/g')" "$(basename "$1")"; }
box_stamp() { printf '%s-%s' "$(date +%Y%m%d-%H%M%S)" "$$"; }

box_owner() {
    printf 'Made by   %s\n' "$ROOT/tools/$1"
    printf 'Run by    %s on %s, process %s\n' "$(id -un)" "$(hostname -s)" "$$"
    printf 'Made on   %s\n' "$(date '+%Y-%m-%d %H:%M %Z')"
    printf 'Removed   by that run when it ends. A day after the date above nothing uses it: delete it.\n'
}

box_old() { [ -z "$3" ] || printf '%s: left on %s by an earlier run, or in use by another one:\n%s\n' "$1" "$2" "$3" >&2; }

# box_name <tool> <stamp>
box_name() {
    BOX="$BOXWORK\\$(box_kind "$1")-$2"
    BOXF=$(printf '%s' "$BOX" | tr '\\' '/')
}

# box_find <tool> <stamp>: the folder of a run cut short, to go on with
box_find() {
    box_name "$1" "$2"
    box_ssh "if exist \"$BOX\\OWNER.txt\" (exit 0) else (exit 1)" && return 0
    printf '%s\n' "$1: no $BOX on $WINDOWS" >&2; BOX=""; return 1
}

# box_open <tool> [<stamp>]
box_open() {
    box_name "$1" "${2:-$(box_stamp)}"
    box_old "$1" "$WINDOWS" "$(box_ssh "dir /b /ad \"$BOXWORK\\$(box_kind "$1")-*\" 2>nul" | tr -d '\r')"
    _note=$(mktemp)
    box_owner "$1" | awk '{ printf "%s\r\n", $0 }' > "$_note"
    # an existing folder of the name is some other run's, and mkdir fails on it
    if ! box_ssh "mkdir \"$BOX\"" > /dev/null 2>&1; then
        rm -f "$_note"; printf '%s\n' "$1: cannot make $BOX on $WINDOWS" >&2; BOX=""; return 1
    fi
    scp -q -o BatchMode=yes "$_note" "$WINDOWS:$BOXF/OWNER.txt" && { rm -f "$_note"; return 0; }
    rm -f "$_note"; printf '%s\n' "$1: cannot write $BOX\\OWNER.txt on $WINDOWS" >&2; box_close; return 1
}

box_kept() {
    printf '%s\n' "kept on $WINDOWS: $BOX ($1)" "  remove it with: ssh $WINDOWS 'rmdir /s /q $BOX'" >&2
    BOX=""
}

box_close() {
    [ -n "$BOX" ] || return 0
    [ "${KEEP_BOX:-0}" = 1 ] && { box_kept KEEP_BOX=1; return 0; }
    for _try in 1 2 3; do
        box_ssh "rmdir /s /q \"$BOX\" 2>nul & if exist \"$BOX\" (exit 1) else (exit 0)" > /dev/null 2>&1 && { BOX=""; return 0; }
        sleep 3
    done
    box_kept "it could not be removed"
}

lin_open() {
    LBOX=$LINWORK/$(box_kind "$1")-$(box_stamp)
    box_old "$1" "$LINUX" "$(lin_ssh "ls -d $LINWORK/$(box_kind "$1")-* 2>/dev/null" < /dev/null)"
    box_owner "$1" | lin_ssh "mkdir -p $LINWORK && mkdir $LBOX && cat > $LBOX/OWNER.txt" && return 0
    echo "$1: cannot make ~/$LBOX on $LINUX" >&2; LBOX=""; return 1
}

lin_close() {
    [ -n "$LBOX" ] || return 0
    if [ "${KEEP_BOX:-0}" != 1 ] && lin_ssh "rm -rf ./$LBOX" < /dev/null; then LBOX=""; return 0; fi
    echo "kept on $LINUX: ~/$LBOX" >&2; LBOX=""
}
