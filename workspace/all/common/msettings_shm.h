#ifndef MSETTINGS_SHM_H
#define MSETTINGS_SHM_H

#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static inline int msettings_shm_lock(void) {
	int fd = open("/tmp/.msettings.lock", O_CREAT | O_RDWR | O_CLOEXEC, 0644);
	if (fd < 0) return -1;
	while (flock(fd, LOCK_EX) == -1) {
		if (errno == EINTR) continue;
		close(fd);
		return -1;
	}
	return fd;
}

static inline void msettings_shm_unlock(int fd) {
	if (fd >= 0) {
		flock(fd, LOCK_UN);
		close(fd);
	}
}

// Must be called while holding msettings_shm_lock().
static inline void *msettings_shm_open(const char *key, size_t size, int *shm_fd, int *is_host) {
	*is_host = 0;
	*shm_fd = shm_open(key, O_RDWR | O_CREAT | O_EXCL, 0644);
	if (*shm_fd == -1 && errno == EEXIST) {
		*shm_fd = shm_open(key, O_RDWR, 0644);
		if (*shm_fd < 0) return NULL;
		struct stat st;
		if (fstat(*shm_fd, &st) != 0) {
			close(*shm_fd);
			*shm_fd = -1;
			return NULL;
		}
		if (st.st_size >= (off_t)size) {
			void *map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, *shm_fd, 0);
			if (map != MAP_FAILED) return map;
			close(*shm_fd);
			*shm_fd = -1;
			return NULL;
		}
		// Stale undersized object; replace under lock.
		close(*shm_fd);
		*shm_fd = -1;
		if (shm_unlink(key) != 0) return NULL;
		*shm_fd = shm_open(key, O_RDWR | O_CREAT | O_EXCL, 0644);
	}
	if (*shm_fd < 0) return NULL;
	if (ftruncate(*shm_fd, size) == 0) {
		void *map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, *shm_fd, 0);
		if (map != MAP_FAILED) {
			*is_host = 1;
			return map;
		}
	}
	close(*shm_fd);
	*shm_fd = -1;
	shm_unlink(key);
	return NULL;
}

static inline void msettings_shm_close(const char *key, void *map, size_t size, int *shm_fd, int *is_host, int is_fallback) {
	int was_host = *is_host;
	if (map && !is_fallback) munmap(map, size);
	*is_host = 0;
	if (*shm_fd >= 0) {
		close(*shm_fd);
		*shm_fd = -1;
	}
	if (was_host) {
		int lock_fd = msettings_shm_lock();
		if (lock_fd >= 0) {
			shm_unlink(key);
			msettings_shm_unlock(lock_fd);
		}
	}
}

#endif
