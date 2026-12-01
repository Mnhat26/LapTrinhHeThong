/*
 * walk.c - duyệt đệ quy thư mục cho tuỳ chọn -r.
 *
 * Với mỗi thư mục:
 *   1. opendir()/readdir() đọc hết tên các mục (bỏ "." và ".."),
 *      closedir() ngay để không giữ quá nhiều file descriptor khi cây sâu.
 *   2. Sắp xếp tên để output luôn theo cùng một thứ tự.
 *   3. In từng mục; mục nào là thư mục thì gọi đệ quy.
 *
 * print_file_info() dùng lstat(), nên symlink trỏ tới thư mục được xem là
 * symlink và không bị đi vào -> không lặp vô hạn (ví dụ symlink "up" -> "..").
 */
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "finfo.h"

static int
cmp_names(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void
free_names(char **names, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		free(names[i]);
	free(names);
}

/*
 * Đọc tên các mục trong dirpath vào mảng cấp phát động, đã sắp xếp.
 * Trả về 0 nếu thành công; -1 nếu lỗi (errno cho biết lý do).
 */
static int
read_names(const char *dirpath, char ***namesp, size_t *countp)
{
	DIR *dp;
	struct dirent *de;
	char **names = NULL, **tmp;
	size_t n = 0, cap = 0;
	int saved;

	if ((dp = opendir(dirpath)) == NULL)
		return -1;

	for (;;) {
		errno = 0;	/* readdir() trả NULL cả khi hết lẫn khi lỗi */
		if ((de = readdir(dp)) == NULL)
			break;
		if (strcmp(de->d_name, ".") == 0 ||
		    strcmp(de->d_name, "..") == 0)
			continue;
		if (n == cap) {
			cap = cap ? cap * 2 : 16;
			tmp = realloc(names, cap * sizeof(*names));
			if (tmp == NULL)
				goto fail;
			names = tmp;
		}
		if ((names[n] = strdup(de->d_name)) == NULL)
			goto fail;
		n++;
	}
	if (errno != 0)		/* readdir() lỗi chứ không phải hết thư mục */
		goto fail;

	closedir(dp);
	if (n > 1)
		qsort(names, n, sizeof(*names), cmp_names);
	*namesp = names;
	*countp = n;
	return 0;

fail:
	saved = errno;
	free_names(names, n);
	closedir(dp);
	errno = saved;
	return -1;
}

int
walk_dir(const char *dirpath, const struct options *opt)
{
	char **names;
	char child[PATH_MAX];
	const char *sep;
	struct stat st;
	size_t i, n, len;
	int w, status = 0;

	if (read_names(dirpath, &names, &n) == -1) {
		report_error(dirpath, errno);
		return -1;
	}

	/* Tránh "dir//file" khi người dùng gõ "dir/" */
	len = strlen(dirpath);
	sep = (len > 0 && dirpath[len - 1] == '/') ? "" : "/";

	for (i = 0; i < n; i++) {
		w = snprintf(child, sizeof(child), "%s%s%s", dirpath, sep,
		    names[i]);
		if (w < 0 || (size_t)w >= sizeof(child)) {
			/* Đường dẫn dài hơn PATH_MAX: báo lỗi kèm đường dẫn đầy đủ */
			fflush(stdout);
			fprintf(stderr, "finfo: %s%s%s: %s\n", dirpath, sep,
			    names[i], strerror(ENAMETOOLONG));
			status = -1;
			continue;
		}
		if (print_file_info(child, opt, &st) == -1) {
			status = -1;
			continue;
		}
		if (S_ISDIR(st.st_mode) && walk_dir(child, opt) == -1)
			status = -1;
	}

	free_names(names, n);
	return status;
}
