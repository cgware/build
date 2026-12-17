#ifndef CBUILD_SANITIZERS_H
#define CBUILD_SANITIZERS_H

#define SANITIZER_CFLAGS "-O1 -g -fno-omit-frame-pointer"
#define ASAN_LDFLAGS     "-fsanitize=address"
#define UBSAN_LDFLAGS    "-fsanitize=undefined"
#define ASAN_CFLAGS      SANITIZER_CFLAGS " " ASAN_LDFLAGS
#define UBSAN_CFLAGS     SANITIZER_CFLAGS " " UBSAN_LDFLAGS " -fno-sanitize-recover=undefined"

#endif
