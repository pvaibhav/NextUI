#ifndef KEYMON_INPUT_H
#define KEYMON_INPUT_H

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <unistd.h>

static inline void keymon_close_input(int *inputs, struct pollfd *fds, int idx) {
	if (inputs[idx] >= 0) {
		close(inputs[idx]);
		inputs[idx] = -1;
	}
	if (fds) fds[idx].fd = -1;
}

static inline void keymon_open_missing_inputs(int *inputs, struct pollfd *fds, int count) {
	char path[32];
	for (int i = 0; i < count; i++) {
		if (inputs[i] >= 0) continue;
		snprintf(path, sizeof(path), "/dev/input/event%i", i);
		inputs[i] = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fds) fds[i].fd = inputs[i];
	}
}

static inline int keymon_watch_input_dir(void) {
	int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	if (fd < 0) return -1;
	if (inotify_add_watch(fd, "/dev/input", IN_CREATE | IN_ATTRIB | IN_MOVED_TO) < 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static inline void keymon_drain_input_watch(int inotify_fd, int *inputs, struct pollfd *fds, int count) {
	if (inotify_fd < 0) return;
	char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
	int scan = 0;
	for (;;) {
		ssize_t len = read(inotify_fd, buf, sizeof(buf));
		if (len <= 0) {
			if (len < 0 && errno == EINTR) continue;
			break;
		}
		for (char *p = buf; p < buf + len; ) {
			const struct inotify_event *ie = (const struct inotify_event *)p;
			if ((ie->mask & IN_Q_OVERFLOW) || (ie->len > 0 && strncmp(ie->name, "event", 5) == 0))
				scan = 1;
			p += sizeof(struct inotify_event) + ie->len;
		}
	}
	if (scan) keymon_open_missing_inputs(inputs, fds, count);
}

#endif
