# finfo — xem thông tin file bằng C

Project cuối kỳ môn **Lập trình hệ thống**.

> **Đề bài:** Viết chương trình C nhận một hoặc nhiều tên file/thư mục trên dòng lệnh
> và in ra terminal: loại file, số link, quyền, thời gian truy cập cuối, v.v.

`finfo` hoạt động gần giống lệnh `stat` của Unix. Ngoài 4 mục đề yêu cầu, chương trình còn in
chủ sở hữu, nhóm, kích thước, inode, đích của symlink, số major/minor của file thiết bị, ba mốc
thời gian (access/modify/change), **thời gian tạo file** (trên NetBSD), duyệt **đệ quy** thư mục
(`-r`) và **tô màu** theo loại file.

---

## 1. Build và chạy

Môi trường chính là **NetBSD 10.1** (VM `NetBSD2` trong VirtualBox), dùng `cc` (gcc 10.5) và BSD make.

```sh
make          # build ra ./finfo
make test     # chạy bộ test tự động (219 kiểm tra)
sh demo.sh    # kịch bản demo 7 bước khi thuyết trình (Enter để sang bước sau)
make clean
```

Chép code từ Windows vào VM (chạy trong PowerShell, đứng ở thư mục chứa `finfo`):

```powershell
scp -i $HOME\.ssh\netbsd2_ed25519 -P 2222 -r finfo dev@127.0.0.1:
```

Rồi đăng nhập vào VM và build:

```powershell
ssh -i $HOME\.ssh\netbsd2_ed25519 -p 2222 dev@127.0.0.1
```

## 2. Cách dùng

```
usage: finfo [-h] [-r] [-c | -n] file ...
  -r  recurse into directories
  -c  always use colors
  -n  never use colors
  -h  show this help
```

Mặc định chỉ tô màu khi output ra terminal; khi chuyển hướng ra file hoặc pipe (`| grep`) thì tự tắt màu.

**Mã thoát:** `0` khi mọi file đều xem được · `1` khi có ít nhất một file lỗi (chương trình vẫn chạy tiếp các file sau) · `2` khi gõ sai cú pháp.

### Output mẫu (chạy thật trên NetBSD2)

```
$ finfo demo/hello.txt demo/link /dev/null
File: demo/hello.txt
  Type:        regular file
  Permissions: -rwsr-xr-x (4755) [setuid]
  Links:       2
  Owner:       dev (uid 1001)
  Group:       wheel (gid 0)
  Size:        6 bytes
  Blocks:      8 x 512 bytes (IO block 4096)
  Inode:       82351131742476713
  Device:      171, 1
  Access:      2026-12-01 14:30:32.257697486 +0000
  Modify:      2026-12-01 14:30:32.257976855 +0000
  Change:      2026-12-01 14:30:32.275694772 +0000
  Birth:       2026-12-01 14:30:32.257697486 +0000

File: demo/link
  Type:        symbolic link
  Target:      hello.txt
  Permissions: lrwxr-xr-x (0755)
  ...

File: /dev/null
  Type:        character device
  Permissions: crw-rw-rw- (0666)
  ...
  Major/minor: 2, 2
  ...

$ finfo demo/broken khongco
File: demo/broken
  Type:        symbolic link
  Target:      missing (broken)
  ...
finfo: khongco: No such file or directory
```

---

## 3. Thiết kế

### Cấu trúc thư mục

| File | Nội dung | System call / hàm thư viện chính |
|---|---|---|
| `finfo.h` | `struct options`, khai báo hàm dùng chung | — |
| `main.c` | đọc tuỳ chọn, lặp qua các đường dẫn, mã thoát, quyết định tô màu | `getopt`, `isatty`, `getenv` |
| `mode.c` | giải mã `st_mode`: tên loại file, chuỗi `rwx`, bát phân, setuid/setgid/sticky, màu | macro `S_ISREG`, `S_ISDIR`…, bit `S_IRUSR`… |
| `info.c` | lấy thông tin và in một khối | `lstat`, `stat`, `readlink`, `getpwuid`, `getgrgid`, `localtime_r`, `strftime`, `major`/`minor` |
| `walk.c` | duyệt đệ quy thư mục (`-r`) | `opendir`, `readdir`, `closedir`, `qsort` |
| `tests/test.sh` | bộ test tự động, so kết quả với lệnh `stat` của hệ thống | `stat -f` (BSD) |
| `Makefile` | build; chạy được với cả BSD make lẫn GNU make | — |

### Luồng chạy

```
main()
 ├─ getopt: -r, -c, -n, -h
 └─ với mỗi đường dẫn trên dòng lệnh:
      print_file_info(path)          ← lstat() rồi in một khối
      nếu có -r và path là thư mục:
          walk_dir(path)
           ├─ opendir/readdir: đọc hết tên (bỏ "." và ".."), closedir
           ├─ sắp xếp tên
           └─ với mỗi mục: print_file_info(con)
                           nếu là thư mục → walk_dir(con)   (đệ quy)
```

### Trường `st_mode`

```
 loại file (S_IFMT)  | đặc biệt  | chủ  | nhóm | khác
 ─────────────────── | s  s  t   | r w x| r w x| r w x
 S_ISDIR, S_ISREG…   | u  g  sticky
                     | i  i
                     | d  d
```

- Loại file kiểm tra bằng macro (`S_ISDIR(mode)`…), **không** so sánh trực tiếp từng bit.
- `mode & 07777` cho ra con số bát phân giống lệnh `chmod` (ví dụ `4755`).
- Khi có bit đặc biệt, ô `x` được thay: `s` nếu có quyền thực thi, `S` nếu không (với setuid/setgid); `t`/`T` với sticky.

### Các quyết định quan trọng

1. **Dùng `lstat()` chứ không dùng `stat()`.** Với symlink, ta xem chính symlink đó. Đích của nó lấy bằng `readlink()`. Sau đó gọi `stat()` (hàm này đi theo symlink) để kiểm tra đích, và in thêm một ghi chú tuỳ lỗi:
   - `(broken)` nếu đích không tồn tại (`ENOENT`/`ENOTDIR`)
   - `(symlink loop)` nếu các symlink trỏ vòng vào nhau (`ELOOP`)
   - `(cannot check: …)` với các lỗi khác, ví dụ không có quyền vào thư mục chứa đích
2. **Xem file thường không làm thay đổi atime.** `lstat()` chỉ đọc inode chứ không đọc nội dung file. Riêng với `-r`, `opendir`/`readdir` đọc nội dung thư mục nên **atime của thư mục bị cập nhật**. Tuy vậy, giá trị in ra vẫn là giá trị cũ, vì `print_file_info()` chạy trước `walk_dir()`. Bộ test kiểm tra cả hai trường hợp.
3. **Đệ quy không đi theo symlink.** Nhờ dùng `lstat()`, symlink trỏ tới thư mục (kể cả `up -> ..`) không bị đi vào, nên không lặp vô hạn.
4. **Đóng thư mục trước khi đệ quy.** Đọc hết tên rồi gọi `closedir()` ngay, để cây thư mục sâu không làm cạn file descriptor.
5. **Sắp xếp tên** để output luôn theo cùng một thứ tự (thứ tự của `readdir()` không cố định).
6. **Số lớn in qua `intmax_t`/`uintmax_t`** (`%jd`, `%ju`). Inode trên tmpfs của NetBSD có thể tới 17 chữ số.
7. **Lỗi ở một file không làm dừng chương trình.** In `finfo: <path>: <lý do>` ra stderr (dùng `strerror(errno)`), làm tiếp các file sau, rồi trả mã thoát 1.
8. **Code chạy được trên nhiều hệ.** Thời gian lấy từ `st_atim`/`st_mtim`/`st_ctim` (chuẩn POSIX 2008, Linux cũng có). `st_birthtim` được bọc trong `#if defined(__NetBSD__) || defined(__FreeBSD__)`; trên Linux, `major`/`minor` lấy từ `<sys/sysmacros.h>`.

---

## 4. Kiểm thử

`tests/test.sh` tạo trong thư mục tạm đủ các loại file: file thường, hard link, thư mục, symlink, symlink hỏng, FIFO, file setuid/setgid, thư mục sticky, file `chmod 000`, thư mục không vào được, và một cây thư mục có symlink trỏ ngược `..`. Nó cũng dùng `/dev/null` (char device), một block device và một socket có sẵn trên máy.

Sau đó script so **từng trường** finfo in ra với lệnh `stat -f` của NetBSD: số link, quyền dạng chữ và bát phân, owner, group, size, inode, device, ba mốc thời gian (đủ tới nano giây và múi giờ). Ngoài ra còn kiểm tra:
- atime không đổi sau khi chạy finfo
- ghi chú của symlink: hỏng, trỏ vòng, không kiểm tra được
- thứ tự và cách xử lý khi duyệt đệ quy, kể cả cây sâu hơn `PATH_MAX`
- mã thoát và thông báo lỗi, kể cả khi ghi ra stdout thất bại
- bật/tắt màu

Kết quả hiện tại: **219 passed, 0 failed**. Khi chạy bằng root, 3 nhóm test về "Permission denied" được tự động bỏ qua (SKIP), vì root không bị kiểm tra quyền.

NetBSD không có valgrind, nên kiểm tra lỗi bộ nhớ bằng AddressSanitizer + UBSan:

```sh
make clean
make CFLAGS="-Wall -Wextra -O1 -g -fsanitize=address,undefined"
/usr/sbin/paxctl +a finfo     # ASan trên NetBSD cần tắt ASLR cho file chạy này
make test
```

Lần chạy gần nhất: 219/219 test pass. Duyệt cả `/etc` lẫn `/usr/include` cũng không có báo lỗi nào từ sanitizer. Bộ test cũng đã chạy liên tiếp 30 lần, lần nào cũng pass.

---

## 5. Phân công gợi ý (4 người)

| Thành viên | Phụ trách | Phần trong báo cáo |
|---|---|---|
| A | `main.c`, `Makefile`, ghép các module | Tổng quan, cách dùng, xử lý tuỳ chọn và lỗi |
| B | `mode.c` | Cấu trúc `st_mode`, loại file, quyền, setuid/setgid/sticky |
| C | `info.c` | `lstat`/`stat`, inode, owner/group, thời gian, symlink |
| D | `walk.c`, `tests/test.sh` | Duyệt thư mục, kiểm thử, ảnh chụp kết quả |

---

## 6. Câu hỏi vấn đáp hay gặp

- **`stat()` và `lstat()` khác nhau thế nào?** `stat()` đi theo symlink tới file đích; `lstat()` trả thông tin của chính symlink. Với file thường thì hai hàm cho kết quả như nhau.
- **Hard link và symlink khác nhau thế nào?** Hard link là thêm một tên trỏ vào **cùng một inode** (nên `Links` tăng lên, inode giống nhau). Symlink là **một inode riêng** chứa đường dẫn tới file đích, và có thể bị hỏng khi file đích bị xoá.
- **Vì sao thư mục rỗng có 2 link?** Một link là tên của nó trong thư mục cha, một link là `.` bên trong nó. Mỗi thư mục con tạo thêm 1 link (do `..` của con trỏ về nó).
- **atime, mtime, ctime khác nhau thế nào?** atime đổi khi đọc nội dung; mtime đổi khi sửa nội dung; ctime đổi khi inode thay đổi (chmod, chown, thêm link, và cả khi sửa nội dung). **ctime không phải thời gian tạo**: thời gian tạo là `Birth` (`st_birthtim`). Trong `struct stat` chỉ BSD mới có trường này; Linux phải gọi `statx()` (trường `stx_btime`).
- **Vì sao phải dùng macro `S_ISDIR(mode)` mà không viết `mode & S_IFDIR`?** Phần loại file (`S_IFMT`) là một **mã số 4 bit**, không phải các cờ độc lập. Ví dụ `S_IFBLK` = 060000 chứa luôn bit của `S_IFDIR` = 040000, nên `mode & S_IFDIR` sẽ nhận nhầm block device thành thư mục. Macro so sánh đúng cách: `(mode & S_IFMT) == S_IFDIR`.
- **Vì sao atime đôi khi không cập nhật?** Nhiều hệ mount với `noatime`/`relatime` để giảm ghi đĩa.
- **`s` và `S` trong chuỗi quyền nghĩa là gì?** Có bit setuid/setgid và **có** (`s`) hoặc **không có** (`S`) quyền thực thi. Tương tự, sticky là `t`/`T`. Sticky trên thư mục (như `/tmp`) giới hạn việc **xoá và đổi tên**: trong thư mục đó, chỉ chủ file, chủ thư mục hoặc root mới xoá/đổi tên được file. (Việc ai cũng tạo được file trong `/tmp` là nhờ quyền `rwx` cho mọi người, không phải nhờ bit sticky.)
- **Vì sao `Blocks × 512` khác `Size`?** Đĩa cấp phát theo khối, nên file nhỏ vẫn chiếm trọn một khối. File thưa (sparse) có thể có `Size` lớn mà chiếm rất ít khối.
- **Major/minor là gì?** Với file thiết bị, major chỉ driver xử lý, minor chỉ thiết bị cụ thể của driver đó (lấy từ `st_rdev`).
- **Vì sao phải tự thêm `'\0'` sau `readlink()`?** `readlink()` trả về số byte đã đọc và không tự kết thúc chuỗi.
- **Vì sao đặt `errno = 0` trước mỗi lần gọi `readdir()`?** `readdir()` trả `NULL` cả khi hết thư mục lẫn khi gặp lỗi; chỉ có `errno` mới phân biệt được hai trường hợp đó.

---

## 7. Hạn chế đã biết

- **Chưa build/test trên Linux.** Code đã có `#ifdef` cho Linux nhưng chưa được kiểm chứng. Riêng `tests/test.sh` dùng cú pháp `stat -f` của BSD nên chỉ chạy trên NetBSD/FreeBSD.
- **Với `-r`, đường dẫn không được dài quá `PATH_MAX`** (1024 byte trên NetBSD). Mục nào sâu hơn sẽ bị báo `File name too long` (kèm đường dẫn đầy đủ) và bỏ qua, chương trình vẫn làm tiếp các mục khác.
- `-r` cập nhật atime của các thư mục được duyệt (xem quyết định số 2). Tương tự, `readlink()` có thể cập nhật atime **của chính symlink** trên một số file system (ví dụ tmpfs). Giá trị in ra không bị ảnh hưởng vì đã lấy bằng `lstat()` từ trước.
- Với cây thư mục rất lớn, chương trình chạy chậm hơn `ls -lR`: mỗi file đều gọi `getpwuid`/`getgrgid` để tra tên. Có thể tăng tốc bằng cách nhớ lại kết quả tra lần trước.
