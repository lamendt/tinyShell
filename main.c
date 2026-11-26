//Author: Levi Amendt levi.amendt@gmail.com
#define BUF_SIZE 512
#define TOK_NUM 64
#define BLTIN_NUM 4
#define CMD_NUM 32
#define SIG_NUM 3
#define PROC_NUM 1024

#define open(name,flags)        sys3(2,(long)name, (long)flags, 420)
#define exec(path,argv,envp)    sys3(59,(long)path,(long)argv,(long)envp)    
#define write(buf,len)          sys3(1,1,(long)buf,(long)len)
#define fork()                  sys0(57)
#define wait(pid, options)      sys4(61,(long)pid,0,(long)options,0)
#define pipe()                  sys1(22,(long)p)
#define dup(fd1,fd2)            sys2(33,(long)fd1,(long)fd2)
#define close(fd)               sys1(3,(long)fd)
#define exit()                  sys1(60, 0)
#define cd(path)                sys1(80, (long)path)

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
} Cmd;

static long sys0(long num);
static long sys1(long num, long);
static long sys2(long num, long, long);
static long sys3(long num, long, long, long);
static long sys4(long num, long, long, long, long);
static short read(char* buf, short len);
static void setSig(int signal, void (handler)(int));

static char tok(char* buf);
static char parse();
static void prompt();
static void run(char cmdI);
static void prints(char* str);
static char strcmp(char* s1, char* s2);
static char* strcat(char* start, char* end);

char** envp;
char binpath[BUF_SIZE] = {"/bin/"};
char inputBuf[BUF_SIZE];
char* toks[TOK_NUM];
Cmd cmds[CMD_NUM];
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
        if (*buf <= ' ') {
            *buf = '\0';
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
    char cmdI = 0;
    cmds[0] = (Cmd){0,0,toks[0],0};
    for(char tokI = 0; tokI < numTok; tokI++) {
        char* t = toks[tokI];
        if(strcmp(t,"|")) {
            toks[tokI++] = 0;
            pipe();
            cmds[cmdI].outfd = p[1];
            cmds[++cmdI] = (Cmd){0,0,toks[tokI],tokI};
            cmds[cmdI].infd = p[0];
        }
        else if (strcmp(t,">")) {
            toks[tokI++] = 0;
            int fd = open(toks[tokI], 0x241);
            cmds[cmdI].outfd = fd;
        }
        else if (strcmp(t,">>")) {
            toks[tokI++] = 0;
            int fd = open(toks[tokI], 0x441);
            cmds[cmdI].outfd = fd;
        }
        else if (strcmp(t,"<")) {
            toks[tokI++] = 0;
            int fd = open(toks[tokI], 0);
            cmds[cmdI].infd = fd;
        }   
        else if (strcmp(t,"&&")) {
            toks[tokI++] = 0;
            cmds[++cmdI] = (Cmd){0,0,toks[tokI],tokI};
        }
    }
    return cmdI + 1;
}

void prompt() {
    prints("$ ");
    short n = read(inputBuf, BUF_SIZE);
    if (n==1) return;
    char numcmd = parse();
    for (char i = 0; i < numcmd; i++) {
        run(i);
    }    
    return;
}

void run(char cmdI) {
    Cmd cmd = cmds[cmdI];
    if(strcmp(cmd.name, "exit")) {
        exit();
    }
    if(strcmp(cmd.name, "cd")) {
        cd(toks[cmd.argvI+1]);
        return;
    }
    int pid = fork();
    if (pid == 0) {
        for (char i = 0; i < SIG_NUM; i++) {
            setSig(sigs[i], (void*) 0);
        }
        if(cmd.infd) {
            dup(cmd.infd, 0);
            close(cmd.infd);
        }
        if(cmd.outfd) {
            dup(cmd.outfd, 1);
            close(cmd.outfd);
        }
        exec(cmd.name, &toks[cmd.argvI], envp);
        exec(strcat(binpath,cmd.name), &toks[cmd.argvI], envp);
        prints("Err\n");
        exit();
    }
    else {
        if (cmd.infd > 2) close(cmd.infd);
        if (cmd.outfd > 2) close(cmd.outfd);
        wait(pid, 2);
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

short read(char* buf, short len) {
    short n = sys3(0,0,(long)buf,(long)len);
    buf[n - 1] = '\0';
    return n;
}

void setSig(int sig, void(*handler)(int)) {
    long n;
    sigaction sa = {handler, 0x04000000, 0, 0};
    sys4(13,(long)sig,(long)&sa,0,8);
    return;
}

long sys0(long num) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(num): "rcx", "r11", "memory");
    return n;
}

long sys1(long num, long p1) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(num), "D"(p1): "rcx", "r11", "memory");
    return n;
}

long sys2(long num, long p1, long p2) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(num), "D"(p1), "S"(p2): "rcx", "r11", "memory");
    return n;
}

long sys3(long num, long p1, long p2, long p3) {
    long n;
    asm volatile("syscall": "=a"(n): "a"(num), "D"(p1), "S"(p2), "d"(p3): "rcx", "r11", "memory");
    return n;
}

long sys4(long num, long p1, long p2, long p3, long p4) {
    long n;
    register long r10 asm("r10") = p4;
    asm volatile("syscall": "=a"(n): "a"(num), "D"(p1), "S"(p2), "d"(p3), "r"(r10): "rcx", "r11", "memory");
    return n;
}

