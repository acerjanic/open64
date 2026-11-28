/*
 * stdio.h for an IRIX host (Iridium's Open64 step 6), first on the
 * IRIX-host build's include path, ahead of IRIX's own <stdio.h>.
 *
 * IRIX's libc has neither getline (POSIX 2008) nor asprintf (a GNU and
 * BSD extension), which IPA's devirtualization input, the inliner's skip
 * list and IPA's linker lookup use.  These are small local versions with
 * the same contract, built on IRIX's realloc and vsnprintf.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of version 2 of the GNU General Public License as
 * published by the Free Software Foundation.
 */
#include_next <stdio.h>

#ifndef IRIX_HOST_STDIO_H
#define IRIX_HOST_STDIO_H

#include <stdarg.h>
#include <stdlib.h>
#include <sys/types.h>

static __inline__ ssize_t
getline (char **lineptr, size_t *n, FILE *stream)
{
  size_t len = 0;
  int c;
  if (*lineptr == NULL || *n == 0) {
    *n = 128;
    *lineptr = (char *) realloc (*lineptr, *n);
    if (*lineptr == NULL)
      return -1;
  }
  while ((c = getc (stream)) != EOF) {
    if (len + 2 > *n) {
      size_t m = *n * 2;
      char *p = (char *) realloc (*lineptr, m);
      if (p == NULL)
	return -1;
      *lineptr = p;
      *n = m;
    }
    (*lineptr)[len++] = (char) c;
    if (c == '\n')
      break;
  }
  if (len == 0)
    return -1;
  (*lineptr)[len] = '\0';
  return (ssize_t) len;
}

/* libiberty.h declares asprintf extern unless HAVE_DECL_ASPRINTF says
   the host has one; this is the host's. */
#define HAVE_DECL_ASPRINTF 1
static __inline__ int
asprintf (char **strp, const char *fmt, ...)
{
  va_list ap;
  int len;
  va_start (ap, fmt);
  len = vsnprintf (NULL, 0, fmt, ap);
  va_end (ap);
  if (len < 0)
    return -1;
  *strp = (char *) malloc ((size_t) len + 1);
  if (*strp == NULL)
    return -1;
  va_start (ap, fmt);
  len = vsnprintf (*strp, (size_t) len + 1, fmt, ap);
  va_end (ap);
  return len;
}

#endif /* IRIX_HOST_STDIO_H */
