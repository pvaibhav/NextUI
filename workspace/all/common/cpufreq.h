// Direct sysfs CPU/GPU frequency scaling helpers.
//
// Header-only (`static inline`) so each platform's platform.c can include it
// without adding a new source file to every makefile.

#ifndef CPUFREQ_H
#define CPUFREQ_H

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifndef CPUFREQ_SYSFS_ROOT
#define CPUFREQ_SYSFS_ROOT "/sys"
#endif

#define CPUFREQ_GOV_SCHEDUTIL    "schedutil"
#define CPUFREQ_GOV_PERFORMANCE  "performance"
#define CPUFREQ_GOV_CONSERVATIVE "conservative"

enum {
	CPUFREQ_MAX_POLICIES = 4,
	CPUFREQ_MAX_FREQS    = 64,
	CPUFREQ_MAX_GPUS     = 4,
};

typedef enum {
	CPUFREQ_MAX,
	CPUFREQ_SECOND_MAX,
	CPUFREQ_MID,
} CpuFreqCap;

typedef enum {
	CPUFREQ_GPU_MIN,
	CPUFREQ_GPU_MAX,
} CpuFreqGpuFloor;

typedef struct {
	int id;
	int dirfd;
	unsigned long freqs[CPUFREQ_MAX_FREQS];
	int count;
} CpuFreqPolicy;

typedef struct {
	int dirfd;
	unsigned long min_freq;
	unsigned long max_freq;
} CpuFreqGpuDev;

///////////////////////////////
// Sysfs attribute I/O

static inline void cpufreq_write_buf(int dirfd, const char *attr, const char *buf, int len) {
	if (len <= 0) return;
	int fd = openat(dirfd, attr, O_WRONLY | O_TRUNC | O_CLOEXEC);
	if (fd < 0) return;
	if (write(fd, buf, (size_t)len) < 0) {}
	close(fd);
}

static inline void cpufreq_write_str(int dirfd, const char *attr, const char *value) {
	char buf[64];
	int len = snprintf(buf, sizeof(buf), "%s\n", value);
	if (len > 0 && len < (int)sizeof(buf))
		cpufreq_write_buf(dirfd, attr, buf, len);
}

static inline void cpufreq_write_ulong(int dirfd, const char *attr, unsigned long value) {
	char buf[32];
	int len = snprintf(buf, sizeof(buf), "%lu\n", value);
	if (len > 0 && len < (int)sizeof(buf))
		cpufreq_write_buf(dirfd, attr, buf, len);
}

// Parse whitespace-separated frequencies from a sysfs *_available_frequencies
// attribute into a deduplicated, ascending-sorted array.
static inline int cpufreq_read_freqs(int dirfd, const char *attr, unsigned long *out, int max_count) {
	int fd = openat(dirfd, attr, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return 0;

	FILE *fp = fdopen(fd, "r");
	if (!fp) {
		close(fd);
		return 0;
	}

	int count = 0;
	unsigned long freq;
	while (count < max_count && fscanf(fp, "%lu", &freq) == 1) {
		// Find insertion slot in sorted out[0..count-1] and skip duplicates.
		int pos = count;
		while (pos > 0 && out[pos - 1] > freq) pos--;
		if (pos > 0 && out[pos - 1] == freq) continue;

		if (pos < count)
			memmove(&out[pos + 1], &out[pos], (size_t)(count - pos) * sizeof(out[0]));
		out[pos] = freq;
		count++;
	}

	fclose(fp);
	return count;
}

///////////////////////////////
// CPU cpufreq policies

static inline int cpufreq_open_policy_dir(const char *path, CpuFreqPolicy *out) {
	int dirfd = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (dirfd < 0) return 0;

	int count = cpufreq_read_freqs(dirfd, "scaling_available_frequencies", out->freqs, CPUFREQ_MAX_FREQS);
	if (count <= 0) {
		close(dirfd);
		return 0;
	}

	out->dirfd = dirfd;
	out->count = count;
	return 1;
}

// Resolve and cache the sysfs directory FD and frequency table for policy_id.
// Tries cpufreq/policy<id> first, falling back to legacy cpu<id>/cpufreq.
static inline const CpuFreqPolicy *cpufreq_load_policy(int policy_id) {
	static CpuFreqPolicy cache[CPUFREQ_MAX_POLICIES];
	static int cache_count = 0;

	for (int i = 0; i < cache_count; i++) {
		if (cache[i].id == policy_id)
			return cache[i].count > 0 ? &cache[i] : NULL;
	}
	if (cache_count >= CPUFREQ_MAX_POLICIES) return NULL;

	CpuFreqPolicy *entry = &cache[cache_count++];
	entry->id = policy_id;
	entry->dirfd = -1;
	entry->count = 0;

	char path[256];
	snprintf(path, sizeof(path), CPUFREQ_SYSFS_ROOT "/devices/system/cpu/cpufreq/policy%d", policy_id);
	if (cpufreq_open_policy_dir(path, entry)) return entry;

	snprintf(path, sizeof(path), CPUFREQ_SYSFS_ROOT "/devices/system/cpu/cpu%d/cpufreq", policy_id);
	if (cpufreq_open_policy_dir(path, entry)) return entry;

	return NULL;
}

static inline void cpufreq_apply(const CpuFreqPolicy *policy, const char *governor, unsigned long max_freq) {
	// Always lower scaling_min_freq to hardware min before writing scaling_max_freq
	// so the kernel constraint (min <= max) holds across every transition.
	cpufreq_write_str(policy->dirfd, "scaling_governor", governor);
	cpufreq_write_ulong(policy->dirfd, "scaling_min_freq", policy->freqs[0]);
	cpufreq_write_ulong(policy->dirfd, "scaling_max_freq", max_freq);
}

// Configure a CPU policy with a relative frequency ceiling.
static inline void cpufreq_set_policy(int policy_id, const char *governor, CpuFreqCap cap) {
	const CpuFreqPolicy *policy = cpufreq_load_policy(policy_id);
	if (!policy) return;

	unsigned long max_freq;
	switch (cap) {
		case CPUFREQ_SECOND_MAX:
			max_freq = (policy->count >= 2) ? policy->freqs[policy->count - 2] : policy->freqs[0];
			break;
		case CPUFREQ_MID:
			max_freq = policy->freqs[(policy->count - 1) / 2];
			break;
		case CPUFREQ_MAX:
		default:
			max_freq = policy->freqs[policy->count - 1];
			break;
	}

	cpufreq_apply(policy, governor, max_freq);
}

// Cap a CPU policy at target_khz if available, otherwise fall back to the midpoint.
static inline void cpufreq_set_policy_khz(int policy_id, const char *governor, unsigned long target_khz) {
	const CpuFreqPolicy *policy = cpufreq_load_policy(policy_id);
	if (!policy) return;

	unsigned long max_freq = policy->freqs[(policy->count - 1) / 2];
	for (int i = 0; i < policy->count; i++) {
		if (policy->freqs[i] == target_khz) {
			max_freq = target_khz;
			break;
		}
	}

	cpufreq_apply(policy, governor, max_freq);
}

///////////////////////////////
// GPU devfreq floor

static inline int cpufreq_scan_gpu_devs(CpuFreqGpuDev *devs, int max_devs) {
	int root_fd = open(CPUFREQ_SYSFS_ROOT "/class/devfreq", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (root_fd < 0) return 0;

	DIR *dir = fdopendir(root_fd);
	if (!dir) {
		close(root_fd);
		return 0;
	}

	int count = 0;
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL && count < max_devs) {
		if (!strstr(ent->d_name, "gpu")) continue;

		int dirfd = openat(root_fd, ent->d_name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (dirfd < 0) continue;

		unsigned long freqs[CPUFREQ_MAX_FREQS];
		int nfreqs = 0;
		if (faccessat(dirfd, "min_freq", W_OK, 0) == 0)
			nfreqs = cpufreq_read_freqs(dirfd, "available_frequencies", freqs, CPUFREQ_MAX_FREQS);

		if (nfreqs <= 0) {
			close(dirfd);
			continue;
		}

		devs[count++] = (CpuFreqGpuDev){
			.dirfd = dirfd,
			.min_freq = freqs[0],
			.max_freq = freqs[nfreqs - 1],
		};
	}

	closedir(dir);
	return count;
}

// Pin min_freq on every writable /sys/class/devfreq/*gpu* device to its
// lowest or highest available frequency.
static inline void cpufreq_set_gpu_floor(CpuFreqGpuFloor floor) {
	static CpuFreqGpuDev devs[CPUFREQ_MAX_GPUS];
	static int count = 0;
	static int scanned = 0;

	if (!scanned) {
		count = cpufreq_scan_gpu_devs(devs, CPUFREQ_MAX_GPUS);
		scanned = 1;
	}

	for (int i = 0; i < count; i++) {
		unsigned long freq = (floor == CPUFREQ_GPU_MAX) ? devs[i].max_freq : devs[i].min_freq;
		cpufreq_write_ulong(devs[i].dirfd, "min_freq", freq);
	}
}

#endif
