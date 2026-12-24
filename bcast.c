// Scratch experiment: which broadcasts can be sent and received on this system?
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
static int port = 28086;
static int mk(in_addr_t ip, int p, int reuse, int *err)
{
	int s = socket(AF_INET, SOCK_DGRAM, 0), on = 1;
	setsockopt(s, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
	if (reuse) {
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#ifdef SO_REUSEPORT
		setsockopt(s, SOL_SOCKET, SO_REUSEPORT, &on, sizeof on);
#endif
	}
	struct sockaddr_in a = {0};
	a.sin_family = AF_INET; a.sin_port = htons(p); a.sin_addr.s_addr = ip;
	*err = bind(s, (struct sockaddr*)&a, sizeof a) ? errno : 0;
	struct timeval tv = {0, 200000};
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	return s;
}
static void got(const char *name, int s)
{
	char b[64]; struct sockaddr_in f; socklen_t n = sizeof f;
	int count = 0;
	while (recvfrom(s, b, sizeof b, 0, (struct sockaddr*)&f, &n) > 0) { ++count; printf("      %s got it from %s\n", name, inet_ntoa(f.sin_addr)); }
	if (!count) printf("      %s got nothing\n", name);
}
static void trial(in_addr_t ip, in_addr_t to)
{
	int e1, e2, e3, e4;
	int main_ = mk(ip, port, 0, &e1);
	int any = mk(INADDR_ANY, port, 1, &e2);
	int bc = mk(INADDR_BROADCAST, port, 1, &e4);
	int tx = mk(ip, port + 1, 0, &e3);
	char t[32]; struct in_addr i = {ip}, d = {to};
	strcpy(t, inet_ntoa(i));
	printf("  from %s to %s; bind own=%d any=%d broadcast=%d sender=%d\n", t, inet_ntoa(d), e1, e2, e4, e3);
	struct sockaddr_in a = {0};
	a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = to;
	int r = sendto(tx, "hi", 2, 0, (struct sockaddr*)&a, sizeof a);
	printf("    send: %d errno %d %s\n", r, r < 0 ? errno : 0, r < 0 ? strerror(errno) : "");
	if (r > 0) { got("own", main_); if (!e2) got("any", any); if (!e4) got("broadcast", bc); }
	close(main_); close(any); close(bc); close(tx);
	port += 2;
}
int main(void)
{
	struct ifaddrs *l; getifaddrs(&l);
	printf("uid %d\n", getuid());
	for (struct ifaddrs *i = l; i; i = i->ifa_next) {
		if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
		in_addr_t ip = ((struct sockaddr_in*)i->ifa_addr)->sin_addr.s_addr;
		printf("%s flags %x %s\n", i->ifa_name, i->ifa_flags, inet_ntoa(((struct sockaddr_in*)i->ifa_addr)->sin_addr));
		trial(ip, INADDR_BROADCAST);
		if ((i->ifa_flags & IFF_BROADCAST) && i->ifa_broadaddr) trial(ip, ((struct sockaddr_in*)i->ifa_broadaddr)->sin_addr.s_addr);
		trial(ip, ip);
	}
	return 0;
}
