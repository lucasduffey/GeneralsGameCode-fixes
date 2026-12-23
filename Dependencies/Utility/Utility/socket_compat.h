/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// This file contains the Winsock names for sockets on non-windows platforms.
// Include it instead of winsock.h.
#pragma once

#ifdef _WIN32

#include <winsock.h>
// Winsock 1 has no name for this type.
typedef int socket_length_t;

#else

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <string.h>
#include <unistd.h>

typedef int SOCKET;
typedef hostent HOSTENT;
typedef socklen_t socket_length_t;

#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif
#ifndef SOCKET_ERROR
#define SOCKET_ERROR (-1)
#endif

#ifndef closesocket
#define closesocket close
#endif

inline int ioctlsocket(SOCKET socket, unsigned long command, unsigned long* argument)
{
  int value = (int)*argument;
  const int result = ioctl(socket, command, &value);
  *argument = (unsigned long)value;
  return result;
}

inline int WSAGetLastError()
{
  return errno;
}

// Like Winsock, this gives each thread its own result. The function of these platforms shares one between all threads.
// It only finds IPv4 addresses.
inline hostent* gethostbyname_per_thread(const char* name)
{
  enum { MAX_ADDRESSES = 32 };
  struct Result
  {
    hostent host;
    char name[256];
    char* aliases[1];
    char* addressList[MAX_ADDRESSES + 1];
    in_addr addresses[MAX_ADDRESSES];
  };
  static thread_local Result result;

  addrinfo hints;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM; // Without this, every address comes once for each socket type.
  addrinfo* found = nullptr;
  if (getaddrinfo(name, nullptr, &hints, &found) != 0)
    return nullptr;

  int count = 0;
  for (const addrinfo* it = found; it != nullptr && count < MAX_ADDRESSES; it = it->ai_next)
  {
    result.addresses[count] = ((const sockaddr_in*)it->ai_addr)->sin_addr;
    result.addressList[count] = (char*)&result.addresses[count];
    ++count;
  }
  freeaddrinfo(found);
  if (count == 0)
    return nullptr;
  result.addressList[count] = nullptr;

  strncpy(result.name, name, sizeof(result.name) - 1);
  result.name[sizeof(result.name) - 1] = 0;
  result.aliases[0] = nullptr;
  result.host.h_name = result.name;
  result.host.h_aliases = result.aliases;
  result.host.h_addrtype = AF_INET;
  result.host.h_length = sizeof(in_addr);
  result.host.h_addr_list = result.addressList;
  return &result.host;
}
#define gethostbyname gethostbyname_per_thread

// Sockets need no startup on these platforms.
struct WSADATA
{
  unsigned short wVersion;
};

#define MAKEWORD(low, high) ((unsigned short)((low) | ((high) << 8)))
#define LOBYTE(value) ((unsigned char)((value) & 0xff))
#define HIBYTE(value) ((unsigned char)(((value) >> 8) & 0xff))

inline int WSAStartup(unsigned short version, WSADATA* data)
{
  data->wVersion = version;
  return 0;
}

inline int WSACleanup()
{
  return 0;
}

#define WSAEINTR EINTR
#define WSAEBADF EBADF
#define WSAEACCES EACCES
#define WSAEFAULT EFAULT
#define WSAEINVAL EINVAL
#define WSAEMFILE EMFILE
#define WSAEWOULDBLOCK EWOULDBLOCK
#define WSAEINPROGRESS EINPROGRESS
#define WSAEALREADY EALREADY
#define WSAENOTSOCK ENOTSOCK
#define WSAEDESTADDRREQ EDESTADDRREQ
#define WSAEMSGSIZE EMSGSIZE
#define WSAEPROTOTYPE EPROTOTYPE
#define WSAENOPROTOOPT ENOPROTOOPT
#define WSAEPROTONOSUPPORT EPROTONOSUPPORT
#define WSAESOCKTNOSUPPORT ESOCKTNOSUPPORT
#define WSAEOPNOTSUPP EOPNOTSUPP
#define WSAEPFNOSUPPORT EPFNOSUPPORT
#define WSAEAFNOSUPPORT EAFNOSUPPORT
#define WSAEADDRINUSE EADDRINUSE
#define WSAEADDRNOTAVAIL EADDRNOTAVAIL
#define WSAENETDOWN ENETDOWN
#define WSAENETUNREACH ENETUNREACH
#define WSAENETRESET ENETRESET
#define WSAECONNABORTED ECONNABORTED
#define WSAECONNRESET ECONNRESET
#define WSAENOBUFS ENOBUFS
#define WSAEISCONN EISCONN
#define WSAENOTCONN ENOTCONN
#define WSAESHUTDOWN ESHUTDOWN
#define WSAETOOMANYREFS ETOOMANYREFS
#define WSAETIMEDOUT ETIMEDOUT
#define WSAECONNREFUSED ECONNREFUSED
#define WSAELOOP ELOOP
#define WSAENAMETOOLONG ENAMETOOLONG
#define WSAEHOSTDOWN EHOSTDOWN
#define WSAEHOSTUNREACH EHOSTUNREACH
#define WSAENOTEMPTY ENOTEMPTY
#define WSAEUSERS EUSERS
#define WSAEDQUOT EDQUOT
#define WSAESTALE ESTALE
#define WSAEREMOTE EREMOTE

// These have no equivalent. They have their Windows values, which are no errno values.
#define WSABASEERR 10000
#define WSAEPROCLIM 10067
#define WSASYSNOTREADY 10091
#define WSAVERNOTSUPPORTED 10092
#define WSANOTINITIALISED 10093
#define WSAEDISCON 10101
#define WSAHOST_NOT_FOUND 11001
#define WSATRY_AGAIN 11002
#define WSANO_RECOVERY 11003
#define WSANO_DATA 11004

#endif
