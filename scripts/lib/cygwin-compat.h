/* SPDX-License-Identifier: GPL-2.0-only */
/* Linux-only names used by kernel host programs, for Cygwin. */
#ifndef WISDOM_CYGWIN_COMPAT_H
#define WISDOM_CYGWIN_COMPAT_H

/* This header comes first, so the sources' own definition would be too late. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>

#ifndef O_LARGEFILE
#define O_LARGEFILE 0	/* off_t is always 64 bits */
#endif

/* Callers fall back to read() and write(). */
static inline ssize_t copy_file_range(int in, off_t *oin, int out, off_t *oout,
				      size_t len, unsigned int flags)
{
	(void)in; (void)oin; (void)out; (void)oout; (void)len; (void)flags;
	errno = ENOSYS;
	return -1;
}

#endif
