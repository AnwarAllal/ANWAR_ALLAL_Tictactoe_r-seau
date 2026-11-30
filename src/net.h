#pragma once

bool net_connect(const char* ip, const char* port);
int net_recv(char* buff, int size);
void net_send(const char* msg);
void net_close();
