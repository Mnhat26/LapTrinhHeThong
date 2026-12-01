/*
 * info.c - lấy thông tin một file bằng lstat() và in ra một khối.
 *
 * Dùng lstat() thay vì stat(): nếu path là symlink thì ta xem chính
 * symlink đó (loại "symbolic link", quyền, chủ...) chứ không đi theo nó
 * tới file đích. Đích của symlink được in riêng ở dòng "Target".
 *
 * lstat() chỉ đọc inode, không đọc nội dung file, nên xem một file thường
 * không làm thay đổi thời gian truy cập (atime) của nó. (Với -r, readdir()
 * đọc nội dung thư mục nên atime của thư mục có thể đổi, nhưng giá trị in ra
 * vẫn là giá trị cũ vì khối thông tin được in trước khi duyệt.)
 */
#include <errno.h>
#include <grp.h>
#include <limits.h>
#include <pwd.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/sysmacros.h>	/* major(), minor() trên Linux */
#endif

#include "finfo.h"

/* NetBSD và FreeBSD lưu thêm thời gian tạo file; Linux không có trong stat. */
#if defined(__NetBSD__) || defined(__FreeBSD__)
#define HAVE_BIRTHTIME 1
#endif

/* Nhãn căn lề trái 13 cột để các giá trị thẳng hàng. */
static void
print_label(const char *label)
{
	printf("  %-13s", label);
}

void
report_error(const char *path, int errnum)
{
	fflush(stdout);		/* để thông báo lỗi không chen sai chỗ */
	fprintf(stderr, "finfo: %s: %s\n", path, strerror(errnum));
}

/* In thời gian dạng "2026-12-01 14:06:07.451472463 +0000" theo giờ địa phương. */
static void
print_time(const char *label, const struct timespec *ts)
{
	struct tm tm;
	char date[32], zone[8];

	print_label(label);
	if (localtime_r(&ts->tv_sec, &tm) == NULL) {
		printf("?\n");
		return;
	}
	strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &tm);
	strftime(zone, sizeof(zone), "%z", &tm);
	printf("%s.%09ld %s\n", date, (long)ts->tv_nsec, zone);
}

/*
 * Đích của symlink. Dùng stat() (đi theo symlink) để kiểm tra đích:
 *   ENOENT/ENOTDIR -> đích không tồn tại       -> "(broken)"
 *   ELOOP          -> các symlink trỏ vòng nhau -> "(symlink loop)"
 *   lỗi khác       -> ví dụ không có quyền vào thư mục chứa đích
 */
static void
print_link_target(const char *path)
{
	char target[PATH_MAX];	/* PATH_MAX cũng là giới hạn của kernel */
	struct stat st;
	ssize_t n;

	print_label("Target:");
	n = readlink(path, target, sizeof(target) - 1);
	if (n == -1) {
		printf("? (%s)\n", strerror(errno));
		return;
	}
	target[n] = '\0';	/* readlink() không tự thêm '\0' */

	if (stat(path, &st) == 0)
		printf("%s\n", target);
	else if (errno == ENOENT || errno == ENOTDIR)
		printf("%s (broken)\n", target);
	else if (errno == ELOOP)
		printf("%s (symlink loop)\n", target);
	else
		printf("%s (cannot check: %s)\n", target, strerror(errno));
}

static void
print_owner(const struct stat *st)
{
	struct passwd *pw = getpwuid(st->st_uid);
	struct group *gr = getgrgid(st->st_gid);

	/* Không tra được tên (user đã bị xoá...) thì in số thay cho tên */
	print_label("Owner:");
	if (pw != NULL)
		printf("%s", pw->pw_name);
	else
		printf("%lu", (unsigned long)st->st_uid);
	printf(" (uid %lu)\n", (unsigned long)st->st_uid);

	print_label("Group:");
	if (gr != NULL)
		printf("%s", gr->gr_name);
	else
		printf("%lu", (unsigned long)st->st_gid);
	printf(" (gid %lu)\n", (unsigned long)st->st_gid);
}

#ifdef HAVE_BIRTHTIME
static void
print_birth(const struct stat *st)
{
	const struct timespec *ts = &st->st_birthtim;

	/* File system không hỗ trợ thì giá trị là 0 (hoặc -1) */
	if (ts->tv_sec <= 0 && ts->tv_nsec == 0) {
		print_label("Birth:");
		printf("-\n");
		return;
	}
	print_time("Birth:", ts);
}
#endif

/* Mỗi khối cách khối trước một dòng trống. */
static int first_block = 1;

int
print_file_info(const char *path, const struct options *opt, struct stat *out)
{
	struct stat st;
	const char *color, *reset;

	if (lstat(path, &st) == -1) {
		report_error(path, errno);
		return -1;
	}
	if (out != NULL)
		*out = st;

	color = opt->color ? type_color(st.st_mode) : "";
	reset = color[0] != '\0' ? COLOR_RESET : "";

	if (!first_block)
		putchar('\n');
	first_block = 0;

	printf("File: %s%s%s\n", color, path, reset);

	print_label("Type:");
	printf("%s%s%s\n", color, file_type_name(st.st_mode), reset);

	if (S_ISLNK(st.st_mode))
		print_link_target(path);

	print_label("Permissions:");
	print_permissions(st.st_mode);
	putchar('\n');

	print_label("Links:");
	printf("%lu\n", (unsigned long)st.st_nlink);

	print_owner(&st);

	print_label("Size:");
	printf("%jd bytes\n", (intmax_t)st.st_size);

	/* File thiết bị: st_rdev cho biết driver (major) và thiết bị (minor) */
	if (S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode)) {
		print_label("Major/minor:");
		printf("%lu, %lu\n", (unsigned long)major(st.st_rdev),
		    (unsigned long)minor(st.st_rdev));
	}

	print_label("Blocks:");
	printf("%jd x 512 bytes (IO block %jd)\n", (intmax_t)st.st_blocks,
	    (intmax_t)st.st_blksize);

	/* Số inode có thể rất lớn (64 bit) nên in qua uintmax_t */
	print_label("Inode:");
	printf("%ju\n", (uintmax_t)st.st_ino);

	/* File system chứa file (major, minor của st_dev) */
	print_label("Device:");
	printf("%lu, %lu\n", (unsigned long)major(st.st_dev),
	    (unsigned long)minor(st.st_dev));

	print_time("Access:", &st.st_atim);	/* lần đọc nội dung cuối */
	print_time("Modify:", &st.st_mtim);	/* lần sửa nội dung cuối */
	print_time("Change:", &st.st_ctim);	/* lần đổi inode cuối (quyền, chủ, link...) */
#ifdef HAVE_BIRTHTIME
	print_birth(&st);			/* lúc tạo file */
#endif
	return 0;
}
