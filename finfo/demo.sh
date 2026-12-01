#!/bin/sh
#
# Kich ban demo finfo khi thuyet trinh:   sh demo.sh
# Moi buoc xoa man hinh, in lenh se chay, chay no, roi cho nhan Enter.
# (Chu khong dau de hien dung tren console NetBSD.)

SRC=$(cd "$(dirname "$0")" && pwd)
if [ ! -x "$SRC/finfo" ]; then
	echo "Chua co $SRC/finfo - hay chay make truoc." >&2
	exit 1
fi
PATH=$SRC:$PATH
export PATH

# Thu muc demo co du cac loai file
D=/tmp/finfo-demo
rm -rf "$D"
mkdir -p "$D/sub/deeper"
cd "$D" || exit 1
printf 'hello\n' > hello.txt
ln hello.txt hard.txt                   # hard link -> Links: 2
ln -s hello.txt link                    # symlink hop le
ln -s missing broken                    # symlink hong
ln -s loop2 loop1
ln -s loop1 loop2                       # symlink tro vong
printf '#!/bin/sh\necho hi\n' > run.sh
chmod 4755 run.sh                       # setuid
mkfifo pipe
touch sub/a.txt sub/deeper/b.txt
touch -a -t 202001011200.00 hello.txt   # atime = 2020-01-01 12:00

step() {
	printf '\033[2J\033[H'                  # xoa man hinh
	printf '\033[1m== %s ==\033[0m\n' "$1"
	printf '\033[1m$ %s\033[0m\n' "$2"
	sh -c "$2"
	printf '\n[Enter] '
	read dummy
}

step "1. Thong tin day du: loai file, so link, quyen, thoi gian truy cap..." \
    "finfo hello.txt"
step "2. Symlink: hop le / hong / tro vong" \
    "finfo -c link broken loop1 | grep -E 'File|Type|Target'"
step "3. Quyen dac biet: setuid va sticky" \
    "finfo -c run.sh /tmp | grep -E 'File|Type|Permissions'"
step "4. File thiet bi va FIFO" \
    "finfo -c /dev/null pipe | grep -E 'File|Type|Major'"
step "5. Duyet de quy (-r)" \
    "finfo -c -r . | grep '^File'"
step "6. Loi: file khong ton tai - bao loi, van chay tiep, ma thoat 1" \
    "finfo khongco hello.txt > /dev/null; echo \"exit code = \$?\""
step "7. Bo test tu dong (so sanh voi lenh stat cua he thong)" \
    "cd '$SRC' && make test | tail -1"

rm -rf "$D"
printf '\033[2J\033[H'
echo "Het demo."
