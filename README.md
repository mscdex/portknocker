
Description
===========

A simple, cross-platform (UDP) port knocking client for Linux/Windows/macOS/BSD.


Usage
=====

```
# interval_ms defaults to 100
portknocker.com [-t interval_ms] [-i bind_ip] [-p bind_port] dest_ip dest_port[,dest_port...]
```

Example
=======

```
# Knock on 10.1.1.1 at port 5000, then 6000, then 7000, with 200ms between each
$ ./portknocker.com -t 200 10.1.1.1 5000,6000,7000
```
