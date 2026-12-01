/*
 * main.c - điểm vào của finfo: đọc tuỳ chọn, lặp qua các đường dẫn.
 *
 *   finfo [-h] [-r] [-c | -n] file ...
 *
 * Mã thoát:
 *   0  mọi file đều xem được
 *   1  có ít nhất một file lỗi (không tồn tại, không đủ quyền...)
 *   2  dùng sai cú pháp (thiếu tham số, tuỳ chọn lạ)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "finfo.h"

static void
usage(FILE *fp)
{
	fprintf(fp,
	    "usage: finfo [-h] [-r] [-c | -n] file ...\n"
	    "  -r  recurse into directories\n"
	    "  -c  always use colors\n"
	    "  -n  never use colors\n"
	    "  -h  show this help\n");
}

/* Mặc định chỉ tô màu khi in ra terminal thật (không phải pipe/file). */
static int
color_by_default(void)
{
	const char *term = getenv("TERM");

	return isatty(STDOUT_FILENO) && term != NULL &&
	    strcmp(term, "dumb") != 0;
}

int
main(int argc, char *argv[])
{
	struct options opt = { 0, 0 };
	struct stat st;
	int ch, i, color = -1, status = 0;	/* color: -1 tự động */

	while ((ch = getopt(argc, argv, "rcnh")) != -1) {
		switch (ch) {
		case 'r':
			opt.recursive = 1;
			break;
		case 'c':
			color = 1;
			break;
		case 'n':
			color = 0;
			break;
		case 'h':
			usage(stdout);
			return 0;
		default:
			usage(stderr);
			return 2;
		}
	}
	argc -= optind;
	argv += optind;

	if (argc == 0) {
		usage(stderr);
		return 2;
	}

	opt.color = (color == -1) ? color_by_default() : color;

	/* Một file lỗi không làm dừng chương trình: báo lỗi rồi làm file sau */
	for (i = 0; i < argc; i++) {
		if (print_file_info(argv[i], &opt, &st) == -1) {
			status = 1;
			continue;
		}
		if (opt.recursive && S_ISDIR(st.st_mode) &&
		    walk_dir(argv[i], &opt) == -1)
			status = 1;
	}

	/* Ghi ra stdout cũng có thể thất bại (đĩa đầy, stdout bị đóng...) */
	if (fflush(stdout) == EOF || ferror(stdout)) {
		perror("finfo: stdout");
		status = 1;
	}
	return status;
}
