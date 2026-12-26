#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static void usage(const char* prog) {
  fprintf(
    stderr,
    "Usage: %s [-t interval_ms] [-i bind_ip] [-p bind_port] "
    "dest_ip dest_port[,dest_port...]\n",
    prog
  );
  exit(1);
}

static unsigned long parse_number(const char* s,
                                  unsigned long max,
                                  const char* what) {
  char* end;
  unsigned long n;

  errno = 0;
  n = strtoul(s, &end, 10);

  if (errno || !*s || *end || n > max) {
    fprintf(stderr, "Invalid %s: %s\n", what, s);
    exit(1);
  }

  return n;
}

int main(int argc, char** argv) {
  int verbose = 0;
  unsigned long interval = 100;
  unsigned long source_port = 0;
  const char* bind_ip = NULL;
  const char* target_ip;
  char* ports_arg;
  char* token;
  char* saveptr;
  struct sockaddr_in target, local;
  int sock;
  int opt;

  while ((opt = getopt(argc, argv, "t:i:p:v")) != -1) {
    switch (opt) {
      case 't':
        interval = parse_number(optarg, 3600000, "interval");
        break;
      case 'i':
        bind_ip = optarg;
        break;
      case 'p':
        source_port = parse_number(optarg, 65535, "bind port");
        break;
      case 'v':
        verbose = 1;
        break;
      default:
        usage(argv[0]);
    }
  }

  if (argc - optind != 2)
    usage(argv[0]);

  target_ip = argv[optind];
  ports_arg = strdup(argv[optind + 1]);

  if (!ports_arg) {
    perror("strdup");
    return 1;
  }

  memset(&target, 0, sizeof(target));
  target.sin_family = AF_INET;

  if (inet_pton(AF_INET, target_ip, &target.sin_addr) != 1) {
    fprintf(stderr, "Invalid IPv4 address: %s\n", target_ip);
    free(ports_arg);
    return 1;
  }

  sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock < 0) {
    perror("socket");
    free(ports_arg);
    return 1;
  }

  /* Bind to a specific local IP/source port if requested. */
  memset(&local, 0, sizeof(local));
  local.sin_family = AF_INET;
  local.sin_port = htons(source_port);
  local.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind_ip && inet_pton(AF_INET, bind_ip, &local.sin_addr) != 1) {
    fprintf(stderr, "Invalid bind IPv4 address: %s\n", bind_ip);
    close(sock);
    free(ports_arg);
    return 1;
  }
  if (bind(sock, (struct sockaddr*)&local, sizeof(local)) < 0) {
    perror("bind");
    close(sock);
    free(ports_arg);
    return 1;
  }

  /* Send one empty UDP datagram to each port in sequence. */
  for (token = strtok_r(ports_arg, ",", &saveptr);
       token != NULL;
       token = strtok_r(NULL, ",", &saveptr)) {

    unsigned long port = parse_number(token, 65535, "destination port");

    if (port == 0) {
      fprintf(stderr, "Destination port must be between 1 and 65535\n");
      close(sock);
      free(ports_arg);
      return 1;
    }

    target.sin_port = htons(port);

    // Use empty, non-zero length iovec to work around bug in the cosmopolitan
    // Windows implementation of sendto()
    char d = 0;
    if (sendto(sock, &d, 1, 0, (struct sockaddr*)&target, sizeof(target)) < 0) {
      perror("sendto");
      close(sock);
      free(ports_arg);
      return 1;
    }

    if (verbose) {
      printf("Sent UDP packet to %s:%lu\n", target_ip, port);
      fflush(stdout);
    }

    if (saveptr && *saveptr) {
      struct timespec ts;
      clock_gettime(CLOCK_MONOTONIC, &ts);
      ts.tv_nsec += interval * 1000000L;
      ts.tv_sec += ts.tv_nsec / 1000000000L;
      ts.tv_nsec %= 1000000000L;
      while (
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL) == EINTR
      );
    }
  }

  close(sock);
  free(ports_arg);
  return 0;
}
