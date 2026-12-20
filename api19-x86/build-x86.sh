#!/bin/bash
# Buduje libapi19.so dla x86 (Android 4.4) zwyklym gcc -m32, bez NDK (czyste C + libc Androida w czasie dzialania).
set -e
cd "$(dirname "$0")"
W=$(mktemp -d)
# atrapa libc.so tylko po to, by linker zapisal DT_NEEDED=libc.so i znal symbole
cat > $W/stub.c <<'EOS'
int __errno_s; int *__errno(void){return &__errno_s;}
long syscall(long n,...){return 0;} int ioctl(int f,int r,...){return 0;}
void *readdir(void*d){return 0;} int readdir_r(void*d,void*e,void**r){return 0;}
void *fopen(const char*p,const char*m){return 0;} int fclose(void*f){return 0;}
char *fgets(char*s,int n,void*f){return 0;} void *bsd_signal(int s,void*h){return 0;}
EOS
gcc -m32 -shared -nostdlib -fPIC -fno-stack-protector -fcf-protection=none -Wl,--hash-style=sysv \
    -Wl,-soname,libc.so -o $W/libc.so $W/stub.c
gcc -m32 -O2 -Wall -fPIC -ffreestanding -nostdlib -fno-stack-protector -fcf-protection=none \
    -fno-asynchronous-unwind-tables -fvisibility=hidden -shared \
    -Wl,--hash-style=sysv -Wl,-z,noexecstack -Wl,-z,norelro -Wl,-soname,libapi19.so \
    -o libapi19.so api19_x86.c -L$W -lc
strip --strip-unneeded libapi19.so
rm -rf $W
ls -la libapi19.so
