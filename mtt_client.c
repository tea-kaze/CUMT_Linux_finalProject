#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>

#define PORT 8888
#define BUFFER_SIZE 4096

void receive_file(int sockfd, const char *filename, long file_size) {
    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    long remaining = file_size;
    char buffer[BUFFER_SIZE];
    while (remaining > 0) {
        int to_read = (remaining < BUFFER_SIZE) ? remaining : BUFFER_SIZE;
        int n = recv(sockfd, buffer, to_read, 0);
        if (n <= 0) break;
        write(fd, buffer, n);
        remaining -= n;
    }
    close(fd);
    char end[16];
    recv(sockfd, end, 9, 0);
}

void send_file(int sockfd, const char *filepath) {
    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        printf("Error: cannot open file %s\n", filepath);
        return;
    }
    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    char size_str[32];
    snprintf(size_str, sizeof(size_str), "%ld\n", fsize);
    send(sockfd, size_str, strlen(size_str), 0);
    
    char buffer[BUFFER_SIZE];
    size_t n;
    while ((n = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        send(sockfd, buffer, n, 0);
    }
    fclose(fp);
    char ack[8];
    recv(sockfd, ack, 3, 0);
    printf("Upload complete.\n");
}

int main() {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);
    
    if (connect(sockfd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("connect");
        exit(1);
    }
    printf("Connected to server.\n");
    
    char input[BUFFER_SIZE];
    while (1) {
        printf(">>> ");
        fflush(stdout);
        fgets(input, BUFFER_SIZE, stdin);
        input[strcspn(input, "\n")] = '\0';
        if (strcmp(input, "quit") == 0) break;
        
        send(sockfd, input, strlen(input), 0);
        usleep(10000);
        
        if (strncmp(input, "upload", 6) == 0) {
            char *filepath = input + 7;
            send_file(sockfd, filepath);
        } else if (strncmp(input, "download", 8) == 0) {
    char *filename = input + 9;
    // 逐行读取文件头（直到换行符）
    char header[256];
    int idx = 0;
    char ch;
    while (idx < sizeof(header) - 1) {
        if (recv(sockfd, &ch, 1, 0) <= 0) {
            printf("Error: connection broken\n");
            break;
        }
        if (ch == '\n') break;
        header[idx++] = ch;
    }
    header[idx] = '\0';
    
    if (strncmp(header, "FILE_START", 10) == 0) {
        char fname[256];
        long fsize;
        sscanf(header, "FILE_START %s %ld", fname, &fsize);
        receive_file(sockfd, fname, fsize);
        printf("Downloaded %s (%ld bytes)\n", fname, fsize);
    } else {
        printf("Server error: %s\n", header);
    }
} else if (strncmp(input, "exec", 4) == 0) {
            char buffer[BUFFER_SIZE];
            int n;
            while ((n = recv(sockfd, buffer, BUFFER_SIZE-1, 0)) > 0) {
                buffer[n] = '\0';
                printf("%s", buffer);
                if (strstr(buffer, "--- Command finished ---")) break;
            }
        } else {
            char resp[256];
            recv(sockfd, resp, sizeof(resp), 0);
            printf("%s", resp);
        }
    }
    close(sockfd);
    return 0;
}
