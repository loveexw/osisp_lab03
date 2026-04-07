#define _XOPEN_SOURCE
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>

#define SET_BIT(reg, flag)  ((reg) |= (flag))
#define CLEAR_BIT(reg, flag) ((reg) &= ~(flag))

pid_t startNewProcess(const char *path, char *const *argv, char *const *envp);
pid_t startChildProcess(void);
int createNewChild(void);
int terminateLastChild(void);
int terminateAllChildren(void);
int listChildProcesses(void);
int processCommand(const char *command);
void readCommand(char *buffer, int bufferSize);
int getInputChar(void);
int isImmediateCommand(int ch);
char *appendToBuffer(char *buffer, char *end, char ch);
void cleanup(void);

pid_t *childProcesses = NULL;
int numberOfChildren = 0;

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);

    if (atexit(cleanup) != 0) {
        fprintf(stderr, "atexit() registration failed\n");
    }

    char command[256] = {0};
    while (1) {
        readCommand(command, sizeof(command));
        if (!processCommand(command)) {
            break;
        }
    }
    terminateAllChildren();
    return EXIT_SUCCESS;
}

void cleanup(void) {
    if (childProcesses) {
        terminateAllChildren();
    }
}

pid_t startNewProcess(const char *path, char *const *argv, char *const *envp) {
    (void)argv;
    (void)envp;
    pid_t pid = fork();
    if (pid == -1) {
        fprintf(stderr, "fork() failed, errno: %d\n", errno);
        return -1;
    }
    if (pid == 0) {
        char exec_path[512];
        char *child_dir = getenv("CHILD_PATH");
        if (child_dir) {
            if (snprintf(exec_path, sizeof(exec_path), "%s/%s", child_dir, path) >= (int)sizeof(exec_path)) {
                fprintf(stderr, "Path buffer overflow\n");
                exit(EXIT_FAILURE);
            }
        } else {
            if (snprintf(exec_path, sizeof(exec_path), "./%s", path) >= (int)sizeof(exec_path)) {
                fprintf(stderr, "Path buffer overflow\n");
                exit(EXIT_FAILURE);
            }
        }
        if (access(exec_path, X_OK) == -1) {
            fprintf(stderr, "Executable %s not found or not executable, errno: %d\n", exec_path, errno);
            exit(EXIT_FAILURE);
        }
        fprintf(stderr, "Starting child process: %s\n", exec_path);
        char *child_argv[] = { exec_path, NULL };
        if (execve(exec_path, child_argv, environ) == -1) {
            fprintf(stderr, "execve() failed, errno: %d\n", errno);
            exit(EXIT_FAILURE);
        }
    }
    return pid;
}

pid_t startChildProcess(void) {
    return startNewProcess("child", NULL, NULL);
}

int createNewChild(void) {
    pid_t child = startChildProcess();
    if (child == -1) {
        return 0;
    }
    printf("Created child process with PID: %d\n", child);
    int newNumber = numberOfChildren + 1;
    pid_t *newChildProcesses = realloc(childProcesses, sizeof(pid_t) * newNumber);
    if (!newChildProcesses) {
        fprintf(stderr, "realloc() failed, errno: %d\n", errno);
        kill(child, SIGKILL);
        waitpid(child, NULL, 0);
        return 0;
    }
    childProcesses = newChildProcesses;
    childProcesses[numberOfChildren] = child;
    numberOfChildren = newNumber;
    return 1;
}

int terminateLastChild(void) {
    if (numberOfChildren == 0) {
        printf("No children to terminate.\n");
        return 1;
    }
    int index = numberOfChildren - 1;
    printf("Terminating child process with PID: %d\n", childProcesses[index]);
    if (kill(childProcesses[index], SIGKILL) == -1) {
        fprintf(stderr, "kill() failed, errno: %d\n", errno);
    }
    if (waitpid(childProcesses[index], NULL, 0) == -1) {
        fprintf(stderr, "waitpid() failed, errno: %d\n", errno);
    }
    numberOfChildren--;
    return 1;
}

int terminateAllChildren(void) {
    while (numberOfChildren > 0) {
        if (!terminateLastChild()) {
            return 0;
        }
    }
    free(childProcesses);
    childProcesses = NULL;
    printf("All child processes terminated.\n");
    return 1;
}

int listChildProcesses(void) {
    printf("Parent PID: %d\n", getpid());
    for (int i = 0; i < numberOfChildren; i++) {
        char command[50];
        if (snprintf(command, sizeof(command), "ps -p %d -o pid,ppid,cmd", childProcesses[i]) >= (int)sizeof(command)) {
            fprintf(stderr, "Command buffer overflow\n");
            continue;
        }
        system(command);
    }
    return 1;
}

int isImmediateCommand(int ch) {
    return strchr("+-qlk", ch) != NULL;
}

int getInputChar(void) {
    struct termios oldSettings, currentSettings;
    if (tcgetattr(STDIN_FILENO, &oldSettings) == -1) {
        fprintf(stderr, "tcgetattr() failed, errno: %d\n", errno);
        return EOF;
    }
    currentSettings = oldSettings;
    CLEAR_BIT(currentSettings.c_lflag, ECHO);
    CLEAR_BIT(currentSettings.c_lflag, ICANON);
    currentSettings.c_cc[VMIN] = 1;
    currentSettings.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &currentSettings) == -1) {
        fprintf(stderr, "tcsetattr() failed, errno: %d\n", errno);
        return EOF;
    }
    int ch = getchar();
    if (tcsetattr(STDIN_FILENO, TCSANOW, &oldSettings) == -1) {
        fprintf(stderr, "tcsetattr() restore failed, errno: %d\n", errno);
    }
    return ch;
}

char *appendToBuffer(char *buffer, char *end, char ch) {
    if (buffer >= end) {
        return buffer;
    }
    putchar(ch);
    *buffer = ch;
    return buffer + 1;
}

void readCommand(char *buffer, int bufferSize) {
    int ch = 0;
    char *it = buffer;
    char *end = buffer + bufferSize - 1;
    while ((ch = getInputChar()) != '\n' && ch != EOF) {
        if (ch == 127) { // Backspace
            if (it > buffer) {
                it--;
                putchar('\b');
                putchar(' ');
                putchar('\b');
            }
            continue;
        }
        if (isImmediateCommand(ch)) {
            if (it != buffer) {
                putchar('\n');
            }
            *it++ = (char)ch;
            *it = '\0';
            break;
        }
        if (ch == 0x1b) {
            while ((ch = getInputChar()) != -1 && ch != '\n') {
                ;
            }
            break;
        } else {
            it = appendToBuffer(it, end, ch);
        }
        if (it >= end) {
            while ((ch = getInputChar()) != '\n' && ch != EOF)
                ;
            putchar('\n');
            break;
        }
    }
    *it = '\0';
    if (!isImmediateCommand(*buffer) && ch != EOF) {
        putchar('\n');
    }
}

int processCommand(const char *command) {
    if (command[0] == '\0')
        return 1;

    if (strcmp(command, "+") == 0) return createNewChild();
    if (strcmp(command, "-") == 0) return terminateLastChild();
    if (strcmp(command, "l") == 0) return listChildProcesses();
    if (strcmp(command, "k") == 0) return terminateAllChildren();
    if (strcmp(command, "q") == 0) return 0;
    printf("Unknown command: %s\n", command);
    return 1;
}
