#!/bin/sh
#
# Bộ test tự động cho finfo.
#
#   make test                 (hoặc)
#   sh tests/test.sh ./finfo
#
# Ý tưởng: tạo đủ các loại file trong một thư mục tạm, chạy finfo rồi so
# từng trường với lệnh stat(1) có sẵn của NetBSD (dùng làm "đáp án chuẩn").
# Script dùng cú pháp stat -f của BSD nên chỉ chạy trên NetBSD/FreeBSD.

FINFO=${1:-./finfo}
case $FINFO in
/*) ;;
*) FINFO=$(pwd)/$FINFO ;;
esac

if [ ! -x "$FINFO" ]; then
	echo "khong tim thay chuong trinh: $FINFO (chay make truoc)" >&2
	exit 2
fi

PASS=0
FAIL=0
SKIP=0

# root bo qua moi kiem tra quyen, nen cac test "Permission denied" phai bo qua
IS_ROOT=0
[ "$(id -u)" -eq 0 ] && IS_ROOT=1

T=$(mktemp -d /tmp/finfo-test.XXXXXX) || exit 2
cleanup() {
	chmod -R u+rwx "$T" 2>/dev/null
	rm -rf "$T"
}
trap cleanup EXIT
trap 'exit 2' INT TERM

ok() {
	PASS=$((PASS + 1))
}

bad() {
	FAIL=$((FAIL + 1))
	printf 'FAIL: %s\n' "$1"
}

skip() {
	SKIP=$((SKIP + 1))
	printf 'SKIP: %s\n' "$1"
}

# eq <ten test> <mong doi> <thuc te>
eq() {
	if [ "$2" = "$3" ]; then
		ok
	else
		bad "$1: expected [$2], got [$3]"
	fi
}

# field <duong dan> <Nhan>: lay gia tri cua dong "  Nhan: ..." trong output
field() {
	"$FINFO" -n "$1" 2>/dev/null | sed -n "s|^  $2: *||p"
}

# Thoi gian theo dinh dang finfo in ra, chi lay toi giay (19 ky tu dau)
stime() {
	stat -f "%S$1" -t '%Y-%m-%d %H:%M:%S' "$2"
}

# Thoi gian day du nhu finfo in: "YYYY-MM-DD HH:MM:SS.nnnnnnnnn +zzzz"
ftime() {
	printf '%s.%s %s' "$(stime "$1" "$2")" \
	    "$(stat -f "%.9F$1" "$2" | sed 's/.*\.//')" \
	    "$(stat -f "%S$1" -t '%z' "$2")"
}

# ---------------------------------------------------------------------------
# Tao du lieu test
# ---------------------------------------------------------------------------
cd "$T" || exit 2

printf 'hello\n' > reg
chmod 644 reg
ln reg hard                     # hard link -> reg co 2 link
mkdir dir
ln -s reg sym                   # symlink hop le
ln -s nowhere broken            # symlink hong
mkfifo fifo
printf '#!/bin/sh\n' > suid
chmod 4755 suid                 # setuid
printf 'x' > sgid
chmod 2755 sgid                 # setgid
printf 'x' > suidnox
chmod 4644 suidnox              # setuid nhung khong co quyen thuc thi -> 'S'
mkdir sticky
chmod 1777 sticky               # sticky (user thuong chi dat duoc tren thu muc)
printf 'x' > none
chmod 000 none                  # khong co quyen gi
mkdir locked
touch locked/inside
chmod 000 locked                # khong vao duoc thu muc -> lstat bao loi

mkdir -p tree/sub/deep
touch tree/b tree/a tree/sub/c tree/sub/deep/d
ln -s .. tree/sub/up            # symlink tro nguoc len: khong duoc lap vo han

mkdir -p tree2/ok tree2/closed
touch tree2/ok/f
chmod 000 tree2/closed          # thu muc khong doc duoc khi duyet de quy

mkdir priv
touch priv/real
ln -s priv/real privlink        # dich co ton tai nhung khong kiem tra duoc
chmod 000 priv
ln -s loopb loopa
ln -s loopa loopb               # hai symlink tro vong vao nhau

mkdir adir
touch adir/x                    # thu muc de xem atime khi duyet -r

# Cay thu muc sau hon PATH_MAX (1024 byte): "deep/dddddddd/..." x 130 tang
mkdir deep
(
	cd deep || exit 1
	i=0
	while [ $i -lt 130 ]; do
		mkdir dddddddd && cd dddddddd || exit 1
		i=$((i + 1))
	done
)

BLK=$(find /dev -type b 2>/dev/null | head -1)
SOCK=$(find /var/run /tmp -type s 2>/dev/null | head -1)

# ---------------------------------------------------------------------------
# 1. Loai file
# ---------------------------------------------------------------------------
eq "type regular"   "regular file"      "$(field reg Type)"
eq "type directory" "directory"         "$(field dir Type)"
eq "type symlink"   "symbolic link"     "$(field sym Type)"
eq "type fifo"      "FIFO (named pipe)" "$(field fifo Type)"
eq "type chardev"   "character device"  "$(field /dev/null Type)"
if [ -n "$BLK" ]; then
	eq "type blockdev" "block device" "$(field "$BLK" Type)"
fi
if [ -n "$SOCK" ]; then
	eq "type socket" "socket" "$(field "$SOCK" Type)"
fi

# ---------------------------------------------------------------------------
# 2. So tung truong voi stat(1) cua he thong
# ---------------------------------------------------------------------------
for p in reg hard dir sym broken fifo suid sgid suidnox sticky none \
    /dev/null /tmp /etc/passwd /usr/include/stdio.h; do
	eq "links $p" "$(stat -f %l "$p")" "$(field "$p" Links)"
	eq "perms $p" "$(stat -f %Sp "$p")" \
	    "$(field "$p" Permissions | cut -d' ' -f1)"
	eq "octal $p" "$(printf '%04o' $((0$(stat -f %Op "$p") & 07777)))" \
	    "$(field "$p" Permissions | sed 's/^[^(]*(\([0-7]*\)).*/\1/')"
	eq "owner $p" "$(stat -f '%Su (uid %u)' "$p")" "$(field "$p" Owner)"
	eq "group $p" "$(stat -f '%Sg (gid %g)' "$p")" "$(field "$p" Group)"
	eq "size $p" "$(stat -f '%z bytes' "$p")" "$(field "$p" Size)"
	eq "inode $p" "$(stat -f %i "$p")" "$(field "$p" Inode)"
	eq "device $p" "$(stat -f '%Hd, %Ld' "$p")" "$(field "$p" Device)"
done

# Thoi gian: chi dung cac file khong bi tien trinh khac cham vao trong luc
# test. (/bin/sh, /tmp, /dev/null doi atime/mtime lien tuc -> test chap chon)
for p in reg hard dir sym broken fifo suid sgid suidnox sticky none \
    /etc/passwd /usr/include/stdio.h; do
	eq "access $p" "$(stime a "$p")" "$(field "$p" Access | cut -c1-19)"
	eq "modify $p" "$(stime m "$p")" "$(field "$p" Modify | cut -c1-19)"
	eq "change $p" "$(stime c "$p")" "$(field "$p" Change | cut -c1-19)"
done

# Thoi gian day du, ca nano giay va mui gio
for p in reg dir /usr/include/stdio.h; do
	eq "full access $p" "$(ftime a "$p")" "$(field "$p" Access)"
	eq "full modify $p" "$(ftime m "$p")" "$(field "$p" Modify)"
	eq "full change $p" "$(ftime c "$p")" "$(field "$p" Change)"
done

# ---------------------------------------------------------------------------
# 3. Quyen va cac bit dac biet
# ---------------------------------------------------------------------------
eq "plain perms"    "-rw-r--r-- (0644)"          "$(field reg Permissions)"
eq "no perms"       "---------- (0000)"          "$(field none Permissions)"
eq "setuid"         "-rwsr-xr-x (4755) [setuid]" "$(field suid Permissions)"
eq "setgid"         "-rwxr-sr-x (2755) [setgid]" "$(field sgid Permissions)"
eq "setuid no exec" "-rwSr--r-- (4644) [setuid]" "$(field suidnox Permissions)"
eq "sticky dir"     "drwxrwxrwt (1777) [sticky]" "$(field sticky Permissions)"

# ---------------------------------------------------------------------------
# 4. Symlink, device, hard link
# ---------------------------------------------------------------------------
eq "hard link count" "2"                "$(field reg Links)"
eq "symlink target"  "reg"              "$(field sym Target)"
eq "broken symlink"  "nowhere (broken)" "$(field broken Target)"
eq "symlink loop"    "loopb (symlink loop)" "$(field loopa Target)"
eq "no target line"  ""                 "$(field reg Target)"
if [ $IS_ROOT -eq 0 ]; then
	eq "target not checkable" \
	    "priv/real (cannot check: Permission denied)" \
	    "$(field privlink Target)"
else
	skip "target not checkable (running as root)"
fi
eq "dev major/minor" "$(stat -f '%Hr, %Lr' /dev/null)" \
    "$(field /dev/null Major/minor)"
if [ -n "$BLK" ]; then
	eq "block dev major/minor" "$(stat -f '%Hr, %Lr' "$BLK")" \
	    "$(field "$BLK" Major/minor)"
fi
eq "no major/minor for regular" "" "$(field reg Major/minor)"

# ---------------------------------------------------------------------------
# 5. Thoi gian truy cap: hien dung va finfo khong lam thay doi atime
# ---------------------------------------------------------------------------
touch -a -t 202001011200.00 reg
eq "access shown"    "2020-01-01 12:00:00" "$(field reg Access | cut -c1-19)"
eq "atime unchanged" "2020-01-01 12:00:00" "$(stime a reg)"

# Voi -r, readdir() doc noi dung thu muc nen atime cua thu muc co the doi,
# nhung gia tri finfo in ra la gia tri truoc khi duyet.
touch -a -t 202001011200.00 adir
eq "dir atime shown before walking" "2020-01-01 12:00:00" \
    "$("$FINFO" -n -r adir | sed -n 's|^  Access: *||p' | head -1 | cut -c1-19)"

# Thoi gian tao file (NetBSD/FreeBSD co st_birthtim; <= 0 nghia la khong ho tro)
case $(uname) in
NetBSD | FreeBSD)
	if [ "$(stat -f %B reg)" -le 0 ]; then
		want="-"
	else
		want=$(stime B reg)
	fi
	eq "birth time" "$want" "$(field reg Birth | cut -c1-19)"
	;;
esac

# ---------------------------------------------------------------------------
# 6. Nhieu file, loi va ma thoat
# ---------------------------------------------------------------------------
eq "two files -> two blocks" "2" "$("$FINFO" -n reg dir | grep -c '^File: ')"
eq "one blank line between"  "1" "$("$FINFO" -n reg dir | grep -c '^$')"

out=$("$FINFO" -n nonexistent reg 2>"$T/err")
eq "missing file exit code" "1" "$?"
if grep -q 'nonexistent: No such file or directory' "$T/err"; then
	ok
else
	bad "missing file error message: $(cat "$T/err")"
fi
if printf '%s\n' "$out" | grep -q '^File: reg$'; then
	ok
else
	bad "keeps going after an error"
fi

if [ $IS_ROOT -eq 0 ]; then
	"$FINFO" -n locked/inside >/dev/null 2>"$T/err"
	eq "permission denied exit code" "1" "$?"
	if grep -q 'locked/inside: Permission denied' "$T/err"; then
		ok
	else
		bad "permission denied message: $(cat "$T/err")"
	fi
else
	skip "permission denied (running as root)"
fi

"$FINFO" >/dev/null 2>&1
eq "no arguments exit code" "2" "$?"
"$FINFO" -z reg >/dev/null 2>&1
eq "bad option exit code" "2" "$?"
"$FINFO" -h >/dev/null 2>&1
eq "help exit code" "0" "$?"
if "$FINFO" -h 2>/dev/null | grep -q '^usage: finfo \[-h\]'; then
	ok
else
	bad "-h prints usage (listing -h) to stdout"
fi
eq "exit 0 when all ok" "0" "$("$FINFO" -n reg >/dev/null 2>&1; echo $?)"

"$FINFO" -n reg >&- 2>/dev/null
eq "stdout write error exit code" "1" "$?"

# ---------------------------------------------------------------------------
# 7. Duyet de quy (-r)
# ---------------------------------------------------------------------------
eq "not recursive by default" "1" "$("$FINFO" -n tree | grep -c '^File: ')"
eq "-r on a regular file" "1" "$("$FINFO" -n -r reg | grep -c '^File: ')"

got=$("$FINFO" -n -r tree | sed -n 's/^File: //p' | tr '\n' ' ')
eq "recursive order" \
    "tree tree/a tree/b tree/sub tree/sub/c tree/sub/deep tree/sub/deep/d tree/sub/up " \
    "$got"

got=$("$FINFO" -n -r tree/ | sed -n 's/^File: //p' | head -2 | tr '\n' ' ')
eq "trailing slash" "tree/ tree/a " "$got"

if [ $IS_ROOT -eq 0 ]; then
	out=$("$FINFO" -n -r tree2 2>"$T/err")
	eq "unreadable dir exit code" "1" "$?"
	if grep -q 'tree2/closed: Permission denied' "$T/err"; then
		ok
	else
		bad "unreadable dir message: $(cat "$T/err")"
	fi
	if printf '%s\n' "$out" | grep -q '^File: tree2/ok/f$'; then
		ok
	else
		bad "recursion keeps going past unreadable dir"
	fi
else
	skip "unreadable dir during recursion (running as root)"
fi

# Duong dan vuot PATH_MAX: bao loi kem duong dan day du de biet o dau
"$FINFO" -n -r deep >/dev/null 2>"$T/err"
eq "too deep exit code" "1" "$?"
if grep -q '^finfo: deep/dddddddd/.*/dddddddd: File name too long$' "$T/err"
then
	ok
else
	bad "too deep error shows full path: $(head -c 120 "$T/err")"
fi

# ---------------------------------------------------------------------------
# 8. Mau
# ---------------------------------------------------------------------------
ESC=$(printf '\033')
if "$FINFO" -c dir | grep -q "^File: ${ESC}\[1;34mdir"; then
	ok
else
	bad "-c colors a directory blue"
fi
if "$FINFO" dir | grep -q "$ESC"; then
	bad "no colors when output is not a terminal"
else
	ok
fi
if "$FINFO" -c -n dir | grep -q "$ESC"; then
	bad "-n turns colors off"
else
	ok
fi

# ---------------------------------------------------------------------------
printf '\n%d passed, %d failed, %d skipped\n' "$PASS" "$FAIL" "$SKIP"
if [ "$FAIL" -eq 0 ]; then
	exit 0
fi
exit 1
