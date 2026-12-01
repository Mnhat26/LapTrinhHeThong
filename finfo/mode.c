/*
 * mode.c - giải mã trường st_mode: loại file và quyền truy cập.
 *
 * st_mode gồm 2 phần:
 *   - các bit loại file (S_IFMT): kiểm tra bằng macro S_ISREG, S_ISDIR...
 *   - 12 bit thấp: 3 bit đặc biệt (setuid, setgid, sticky) và 9 bit rwx
 *     cho chủ sở hữu / nhóm / người khác.
 */
#include <stdio.h>

#include "finfo.h"

const char *
file_type_name(mode_t mode)
{
	if (S_ISREG(mode))
		return "regular file";
	if (S_ISDIR(mode))
		return "directory";
	if (S_ISLNK(mode))
		return "symbolic link";
	if (S_ISCHR(mode))
		return "character device";
	if (S_ISBLK(mode))
		return "block device";
	if (S_ISFIFO(mode))
		return "FIFO (named pipe)";
	if (S_ISSOCK(mode))
		return "socket";
#ifdef S_ISWHT
	if (S_ISWHT(mode))	/* chỉ có trên BSD (union mount) */
		return "whiteout";
#endif
	return "unknown";
}

/* Ký tự đầu tiên của chuỗi quyền, giống cột đầu của ls -l. */
static char
type_char(mode_t mode)
{
	if (S_ISREG(mode))
		return '-';
	if (S_ISDIR(mode))
		return 'd';
	if (S_ISLNK(mode))
		return 'l';
	if (S_ISCHR(mode))
		return 'c';
	if (S_ISBLK(mode))
		return 'b';
	if (S_ISFIFO(mode))
		return 'p';
	if (S_ISSOCK(mode))
		return 's';
#ifdef S_ISWHT
	if (S_ISWHT(mode))
		return 'w';
#endif
	return '?';
}

/*
 * Ô thực thi của một nhóm quyền. Khi có bit đặc biệt (setuid/setgid/sticky)
 * thì thay 'x' bằng chữ thường (on) nếu có quyền thực thi, chữ hoa (off)
 * nếu không có.
 */
static char
exec_char(mode_t mode, mode_t xbit, mode_t special, char on, char off)
{
	if (mode & special)
		return (mode & xbit) ? on : off;
	return (mode & xbit) ? 'x' : '-';
}

void
mode_to_string(mode_t mode, char *buf)
{
	buf[0] = type_char(mode);

	buf[1] = (mode & S_IRUSR) ? 'r' : '-';
	buf[2] = (mode & S_IWUSR) ? 'w' : '-';
	buf[3] = exec_char(mode, S_IXUSR, S_ISUID, 's', 'S');

	buf[4] = (mode & S_IRGRP) ? 'r' : '-';
	buf[5] = (mode & S_IWGRP) ? 'w' : '-';
	buf[6] = exec_char(mode, S_IXGRP, S_ISGID, 's', 'S');

	buf[7] = (mode & S_IROTH) ? 'r' : '-';
	buf[8] = (mode & S_IWOTH) ? 'w' : '-';
	buf[9] = exec_char(mode, S_IXOTH, S_ISVTX, 't', 'T');

	buf[10] = '\0';
}

void
print_permissions(mode_t mode)
{
	char str[11];
	const char *sep = "";

	mode_to_string(mode, str);
	/* 07777 = 3 bit đặc biệt + 9 bit rwx, in dạng bát phân như chmod */
	printf("%s (%04o)", str, (unsigned int)(mode & 07777));

	if ((mode & (S_ISUID | S_ISGID | S_ISVTX)) == 0)
		return;

	printf(" [");
	if (mode & S_ISUID) {
		printf("%ssetuid", sep);
		sep = " ";
	}
	if (mode & S_ISGID) {
		printf("%ssetgid", sep);
		sep = " ";
	}
	if (mode & S_ISVTX)
		printf("%ssticky", sep);
	printf("]");
}

const char *
type_color(mode_t mode)
{
	if (S_ISDIR(mode))
		return "\033[1;34m";	/* xanh dương đậm */
	if (S_ISLNK(mode))
		return "\033[1;36m";	/* xanh lơ */
	if (S_ISFIFO(mode))
		return "\033[33m";	/* vàng */
	if (S_ISSOCK(mode))
		return "\033[1;35m";	/* tím */
	if (S_ISCHR(mode) || S_ISBLK(mode))
		return "\033[1;33m";	/* vàng đậm */
	if (S_ISREG(mode) && (mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
		return "\033[1;32m";	/* file chạy được: xanh lá */
	return "";
}
