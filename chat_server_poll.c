#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <poll.h>
#include <time.h>

#define PORT 8080
#define MAX_CLIENTS 1024

//Lưu trạng thái client
struct Client {
    int fd;
    char id[32];
    int is_registered; // 0: chưa đăng nhập, 1: đã đăng nhập
} clients[MAX_CLIENTS];

// Hàm gửi tin nhắn tới tất cả client
void send_to_all(int sender_fd, struct pollfd *fds, int nfds, char *msg) {
    // Bắt đầu từ 1 để bỏ qua fds[0] (server_sock)
    for (int i = 1; i < nfds; i++) { 
        if (fds[i].fd != sender_fd) {
            send(fds[i].fd, msg, strlen(msg), 0);
        }
    }
}

int main() {
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server_addr = { .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = INADDR_ANY };
    
    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_sock, 10); // tối đa 10 kết nối

    // Khởi tạo mảng pollfd
    struct pollfd fds[MAX_CLIENTS];
    int nfds = 0;

    // Thêm server socket vào mảng poll
    fds[0].fd = server_sock;
    fds[0].events = POLLIN;
    nfds++;

    memset(clients, 0, sizeof(clients));

    printf("Chat Server is running on port %d (using poll)...\n", PORT);

    while (1) {
        int poll_count = poll(fds, nfds, -1);

        if (poll_count < 0) {
            perror("poll failed");
            break;
        }

        for (int i = 0; i < nfds; i++) {
            if (fds[i].revents & POLLIN) {
                if (fds[i].fd == server_sock) {
                    // Có Client mới kết nối
                    int client_sock = accept(server_sock, NULL, NULL);
                    
                    if (nfds < MAX_CLIENTS) {
                        fds[nfds].fd = client_sock;
                        fds[nfds].events = POLLIN;
                        nfds++;
                        
                        clients[client_sock].fd = client_sock;
                        clients[client_sock].is_registered = 0;
                        char *prompt = "Vui long nhap theo cu phap: client_id: client_name\n";
                        send(client_sock, prompt, strlen(prompt), 0);
                    } else {
                        // Nếu đã đạt giới hạn, từ chối kết nối
                        char *reject_msg = "Server is full!\n";
                        send(client_sock, reject_msg, strlen(reject_msg), 0);
                        close(client_sock);
                    }
                } else {
                    // Có dữ liệu từ client
                    int client_fd = fds[i].fd;
                    char buffer[1024];
                    memset(buffer, 0, sizeof(buffer));
                    int bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

                    if (bytes_received <= 0) { 
                        // Client ngắt kết nối
                        close(client_fd);
                        clients[client_fd].is_registered = 0; // Reset trạng thái
                        
                        // Xóa client khỏi mảng pollfd bằng cách thay thế bằng phần tử cuối
                        fds[i] = fds[nfds - 1];
                        nfds--;
                        i--; // Lùi i lại 1 bước để kiểm tra phần tử vừa được hoán đổi tới
                    } else {
                        buffer[strcspn(buffer, "\r\n")] = 0; // Xóa ký tự xuống dòng
                        
                        if (clients[client_fd].is_registered == 0) {
                            // Xử lý đăng ký ID
                            char id[32], name[32];
                            if (sscanf(buffer, "%31[^:]: %31s", id, name) == 2) {
                                strcpy(clients[client_fd].id, id);
                                clients[client_fd].is_registered = 1;
                                send(client_fd, "Dang ky thanh cong!\n", 20, 0);
                            } else {
                                send(client_fd, "Sai cu phap. Nhap lai: client_id: client_name\n", 46, 0);
                            }
                        } else {
                            // Xử lý chat
                            char out_msg[2048];
                            time_t now = time(NULL);
                            struct tm *t = localtime(&now);
                            sprintf(out_msg, "%04d/%02d/%02d %02d:%02d:%02d %s: %s\n",
                                    t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                                    t->tm_hour, t->tm_min, t->tm_sec,
                                    clients[client_fd].id, buffer);
                            send_to_all(client_fd, fds, nfds, out_msg);
                        }
                    }
                }
            }
        }
    }
    close(server_sock);
    return 0;
}