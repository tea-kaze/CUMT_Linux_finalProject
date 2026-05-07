#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/wait.h>

#define PORT 8888
#define MAX_CLIENTS 10
#define BUFFER_SIZE 4096

pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;
int client_count = 0;

typedef struct {
    int sockfd;
    struct sockaddr_in addr;
} client_info_t;

/* 发送文件给客户端 */
void send_file(int client_fd, const char *filename) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        char *err_msg = "ERROR: File not found\n";
        send(client_fd, err_msg, strlen(err_msg), 0);
        return;
    }
    off_t fsize = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    
    char header[256];
    snprintf(header, sizeof(header), "FILE_START %s %ld\n", filename, fsize);
    send(client_fd, header, strlen(header), 0);
    
    char buffer[BUFFER_SIZE];
    ssize_t n;
    while ((n = read(fd, buffer, BUFFER_SIZE)) > 0) {
        send(client_fd, buffer, n, 0);
    }
    close(fd);
    send(client_fd, "FILE_END\n", 9, 0);
}

/* 接收客户端上传的文件 */
void recv_file(int client_fd, const char *filename) {
    // 逐行读取文件大小（直到遇到换行符）
    char size_line[64];
    int i = 0;
    char c;
    while (i < sizeof(size_line) - 1) {
        if (recv(client_fd, &c, 1, 0) <= 0) {
            send(client_fd, "ERROR: recv size failed\n", 24, 0);
            return;
        }
        if (c == '\n') break;
        size_line[i++] = c;
    }
    size_line[i] = '\0';
    long file_size = atol(size_line);
    if (file_size <= 0) {
        send(client_fd, "ERROR: invalid file size\n", 25, 0);
        return;
    }

    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        send(client_fd, "ERROR: cannot create file\n", 26, 0);
        return;
    }

    long remaining = file_size;
    char buffer[BUFFER_SIZE];
    while (remaining > 0) {
        int to_read = (remaining < BUFFER_SIZE) ? remaining : BUFFER_SIZE;
        int n = recv(client_fd, buffer, to_read, 0);
        if (n <= 0) break;
        write(fd, buffer, n);
        remaining -= n;
    }
    close(fd);
    
    if (remaining == 0)
        send(client_fd, "OK\n", 3, 0);
    else
        send(client_fd, "ERROR: incomplete file\n", 23, 0);
}

/* 执行命令并返回结果 */
void exec_command(int client_fd, const char *cmd) {
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        send(client_fd, "ERROR: pipe creation failed\n", 28, 0);
        return;
    }
    pid_t pid = fork();
    if (pid == -1) {
        send(client_fd, "ERROR: fork failed\n", 19, 0);
        return;
    }
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);
        execl("/bin/sh", "sh", "-c", cmd, NULL);
        exit(1);
    } else {
        close(pipefd[1]);
        char buffer[BUFFER_SIZE];
        ssize_t n;
        while ((n = read(pipefd[0], buffer, BUFFER_SIZE)) > 0) {
            send(client_fd, buffer, n, 0);
        }
        close(pipefd[0]);
        waitpid(pid, NULL, 0);
        send(client_fd, "\n--- Command finished ---\n", 26, 0);
    }
}

/* 处理单个客户端（线程入口） */
void *handle_client(void *arg) {
    client_info_t *info = (client_info_t *)arg;
    int client_fd = info->sockfd;
    free(info);
    
    char buffer[BUFFER_SIZE];
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int n = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if (n <= 0) break;
        buffer[n] = '\0';
        
        if (strncmp(buffer, "upload", 6) == 0) {
            char *filename = buffer + 7;
            filename[strcspn(filename, "\n")] = '\0';
            recv_file(client_fd, filename);
        } else if (strncmp(buffer, "download", 8) == 0) {
            char *filename = buffer + 9;
            filename[strcspn(filename, "\n")] = '\0';
            send_file(client_fd, filename);
        } else if (strncmp(buffer, "exec", 4) == 0) {
            char *cmd = buffer + 5;
            cmd[strcspn(cmd, "\n")] = '\0';
            exec_command(client_fd, cmd);
        } else {
            send(client_fd, "Unknown command\n", 16, 0);
        }
    }
    close(client_fd);
    pthread_mutex_lock(&clients_mutex);
    client_count--;
    pthread_mutex_unlock(&clients_mutex);
    printf("Client disconnected. Current clients: %d\n", client_count);
    return NULL;
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(1);
    }
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }
    listen(server_fd, MAX_CLIENTS);
    printf("Server listening on port %d\n", PORT);
    
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &len);
        if (client_fd < 0) continue;
        
        pthread_mutex_lock(&clients_mutex);
        if (client_count >= MAX_CLIENTS) {
            pthread_mutex_unlock(&clients_mutex);
            close(client_fd);
            continue;
        }
        client_count++;
        pthread_mutex_unlock(&clients_mutex);
        
        client_info_t *info = malloc(sizeof(client_info_t));
        info->sockfd = client_fd;
        info->addr = client_addr;
        
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, info);
        pthread_detach(tid);
        printf("New client connected. Total: %d\n", client_count);
    }
    close(server_fd);
    return 0;
}
