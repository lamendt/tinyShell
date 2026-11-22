//Author: Levi Amendt levi.amendt@gmail.com
#define BUF_SIZE 512
#define TOK_NUM 64
#define CMD_NUM 2
#define PROC_NUM 32
#define SIG_NUM 3

typedef struct {
    void (*handler)(int);
    unsigned long flags;
    void (*restorer)(void);
    unsigned long mask;
} sigaction;

typedef struct {
    int infd;
    int outfd;
    char* name;
    char argvI;
} Proc;

static long write(char* str, long len);
static long read(char* buf, long len);
static long fork();
static long exec(char* path, char* argv[], char* envp[]);
static void exit();
static long wait(long pid, int options);
static long chDir(char* path);
static void pipe();
static int open(char* name, int flags);
static void dup(int fd1, int fd2);
static void close(int fd);

static char tok(char* buf);
static char parse();
static void prompt();
static void run(char procI);
static void prints(char* str);
static char strcmp(char* s1, char* s2);
static char* strcat(char* start, char* end);
static void cd();
static void setSig(int signal, void (handler)(int));


char** envp;
char binpath[BUF_SIZE] = {"/bin/"};
char inputBuf[BUF_SIZE];
char* toks[TOK_NUM];
Proc procs[PROC_NUM];
int p[2];
char sigs[SIG_NUM] = {2,3,20};


    __attribute__((section(".text.startup"), naked, noreturn))
void _start(void) {
    asm volatile(
        "pop %%rdi\n\t"                     // rdi = argc
        "lea 8(%%rsp, %%rdi, 8), %%rax\n\t" // rax = &argv[argc + 1] = envp
        "mov %%rax, %0\n\t"                 // envp = rax
        "call main\n\t"
        : "=m"(envp)
    );
    __builtin_unreachable();
}

    __attribute__((noreturn))
void main(void) {
    for (char i = 0; i < SIG_NUM; i++) {
        setSig(sigs[i], (void*) 1);
    }
    while(1) {
        prompt();
    }
    __builtin_unreachable();
}

char tok(char* buf) {
    char tokI = 0;
    char whitespace = 1;
    while (*buf != '\0') {
        if (*buf <= ' ' || *buf == '|' || *buf == '>' || *buf == '<') {
            switch(*buf) {
            case('|'):
            case('>'):
            case('<'):
            case('\n'):
                toks[tokI++] = buf;
                break;
            default:
                *buf = '\0';
                break;
            }
            whitespace = 1;
        } else {
            if (whitespace) {
                toks[tokI++] = buf;
            }
            whitespace = 0;
        }
        buf++;
    }
    toks[tokI] = 0;
    return tokI;
}

char parse() {
    char numTok = tok(inputBuf);
    char procI = 0;
    procs[0] = (Proc){0,0,toks[0],0};
    for(char tokI = 0; tokI < numTok; tokI++)
        switch (*toks[tokI]) {
        case('|'):
            toks[tokI++] = 0;
            pipe();
            procs[procI].outfd = p[1];
            procs[++procI] = (Proc){0,0,toks[tokI],tokI};
            procs[procI].infd = p[0];
            break;
        case('>'):
            toks[tokI++] = 0;
            int fd = open(toks[tokI++], 0x241);
            procs[procI].outfd = fd;
            break;
        case('<'):
            toks[tokI++] = 0;
            fd = open(toks[tokI++], 0);
            procs[procI].infd = fd;
            break;
        case('\n'):
            toks[tokI++] = 0;
            procs[++procI] = (Proc){0,0,toks[tokI],tokI};
            break;
        default:
            break;
        }
    return procI + 1;
}

void prompt() {
    prints("$ ");
    short n = read(inputBuf, BUF_SIZE);
    if (n==1) return;
    char numProc = parse();
    for (char i = 0; i < numProc; i++) {
        if (strcmp("exit", procs[i].name))
            exit();
        if (strcmp("cd", procs[i].name)) {
            cd();
            break;
        }
        run(i);
    }    
    return;
}

void run(char procI) {
    Proc proc = procs[procI];
    int pid = fork();
    if (pid == 0) {
        for (char i = 0; i < SIG_NUM; i++) {
            setSig(sigs[i], (void*) 0);
        }
        if(proc.infd) {
            dup(proc.infd, 0);
            close(proc.infd);
        }
        if(proc.outfd) {
            dup(proc.outfd, 1);
            close(proc.outfd);
        }
        exec(proc.name, &toks[proc.argvI], envp);
        exec(strcat(binpath,proc.name), &toks[proc.argvI], envp);
        prints("Err\n");
        exit();
    }
    else {
        wait(pid, 0);
        if (proc.infd > 2) close(proc.infd);
        if (proc.outfd > 2) close(proc.outfd);
    }
    return;
}

void prints(char* str) {
    char len = 0;
    for (; str[len] != '\0'; len++);
    write(str, len);
    return;
}

char strcmp(char* str1, char* str2) {
    short i = 0;
    while (str1[i] == str2[i] && str1[i] != '\0') {
        i++;
    }
    if (str1[i] == '\0') return 1;
    return 0;
}

char* strcat(char* start, char* end) {
    char* s = start;
    while (*start != '\0') {
        start++;
    }
    while (*end != '\0') {
        *start = *end;
        start++; end++;
    }
    return s;
}

void cd() {
    chDir(toks[1]);
}

long chDir(char* path) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(80), "D"(path): "rcx", "r11", "memory");
    return n;
}

long write(char* str, long len) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(1), "D"(1), "S"(str), "d"(len): "rcx", "r11", "memory");
    return n;
}

long read(char* buf, long len) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(0), "D"(0), "S"(buf), "d"(len): "rcx", "r11", "memory");
    buf[n - 1] = '\0';
    return n;
}

long fork() {
    long n;
    asm volatile("syscall": "=a"(n): "a"(57): "rcx", "r11", "memory");
    return n;
}

long exec(char* path, char* argv[], char* envp[]) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(59), "D"(path), "S"(argv), "d"(envp): "rcx", "r11", "memory");
    return n;
}

void exit() {
    asm volatile("syscall": : "a"(60), "D"(0): "rcx", "r11");
    return;
}

long wait(long pid, int options) {
    long n;
    register long r10 asm("r10") = 0;
    asm volatile("syscall": "=a"(n): "a"(61), "D"(pid), "S"(0), "d"(options), "r"(r10): "rcx", "r11", "memory");
    return n;
}

void setSig(int sig, void(*handler)(int)) {
    long n;
    sigaction sa = {handler, 0, 0, 0};
    register long r10 asm("r10") = 8;
    asm volatile("syscall": "=a"(n): "a"(13), "D"(sig), "S"(&sa), "d"(0), "r"(r10): "rcx", "r11", "memory");
    return;
}

void pipe() {
    long n;
    asm volatile("syscall": "=a"(n): "a"(22), "D"(p): "rcx", "r11", "memory");
    return;
}

int open(char* name, int flags) {
    int n;
    asm volatile("syscall": "=a"(n): "a"(2), "D"(name), "S"(flags), "d"(420): "rcx", "r11", "memory");
    return n;
}

void dup(int fd1, int fd2) {
    int n;
    asm volatile("syscall": "=a"(n): "a"(33), "D"(fd1), "S"(fd2): "rcx", "r11", "memory");
    return;
}

void close(int fd) {
    int n;
    asm volatile("syscall": "=a"(n): "a"(3), "D"(fd): "rcx", "r11", "memory");
    return;
}


