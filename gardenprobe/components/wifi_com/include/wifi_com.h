#ifndef WIFI_COM_H
#define WIFI_COM_H

void wifi_com_init();
int32_t wifi_http_request(const char *host, const char *port, const char *request, char *res_buf, int res_buf_len);
int32_t wifi_sntp_sync_wait_ms(uint32_t ms);
#endif
