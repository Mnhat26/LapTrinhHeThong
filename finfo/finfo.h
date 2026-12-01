/*
 * finfo.h - khai báo dùng chung cho chương trình finfo.
 *
 * finfo nhận một hoặc nhiều đường dẫn trên dòng lệnh và in ra thông tin
 * của từng file: loại file, số link, quyền, chủ sở hữu, kích thước, inode
 * và các mốc thời gian (truy cập, sửa nội dung, đổi trạng thái, tạo file).
 *
 * Các module:
 *   main.c  - đọc tuỳ chọn dòng lệnh, lặp qua các đường dẫn, mã thoát
 *   mode.c  - loại file và quyền truy cập (giải mã st_mode)
 *   info.c  - gọi lstat() và in khối thông tin của một file
 *   walk.c  - duyệt đệ quy thư mục (tuỳ chọn -r)
 */
#ifndef FINFO_H
#define FINFO_H

#include <sys/types.h>
#include <sys/stat.h>

/* Tuỳ chọn dòng lệnh: main.c điền vào rồi truyền cho các module khác. */
struct options {
	int recursive;	/* -r: duyệt đệ quy vào thư mục */
	int color;	/* khác 0: tô màu theo loại file */
};

/* Mã ANSI để trả màu chữ về mặc định. */
#define COLOR_RESET "\033[0m"

/* ---- mode.c ---- */

/* Tên loại file, ví dụ "directory", "symbolic link". */
const char *file_type_name(mode_t mode);

/* Chuỗi quyền kiểu ls -l, ví dụ "drwxrwxrwt". buf cần ít nhất 11 byte. */
void mode_to_string(mode_t mode, char *buf);

/* In quyền đầy đủ: "drwxrwxrwt (1777) [sticky]" (không xuống dòng). */
void print_permissions(mode_t mode);

/* Mã màu ANSI theo loại file; "" nếu không tô màu loại này. */
const char *type_color(mode_t mode);

/* ---- info.c ---- */

/*
 * Lấy thông tin path bằng lstat() rồi in ra một khối.
 * Nếu out khác NULL thì chép struct stat ra đó để người gọi dùng tiếp.
 * Trả về 0 nếu thành công, -1 nếu lỗi (đã in thông báo ra stderr).
 */
int print_file_info(const char *path, const struct options *opt,
    struct stat *out);

/* In thông báo lỗi dạng "finfo: <path>: <lý do>" ra stderr. */
void report_error(const char *path, int errnum);

/* ---- walk.c ---- */

/*
 * In thông tin mọi mục bên trong thư mục dirpath (theo thứ tự tên),
 * đi sâu vào các thư mục con. Không đi theo symlink nên không bị lặp vô hạn.
 * Trả về 0 nếu không có lỗi nào, -1 nếu có ít nhất một lỗi.
 */
int walk_dir(const char *dirpath, const struct options *opt);

#endif /* FINFO_H */
