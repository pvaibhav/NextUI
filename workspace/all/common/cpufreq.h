// Direct sysfs CPU/GPU frequency scaling helpers.
//
// Header-only (`static inline`) so each platform's platform.c can include it
// without adding a new source file to every makefile.

#ifndef CPUFREQ_H
#define CPUFREQ_H

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "utils.h"

#ifndef CPUFREQ_SYSFS_ROOT
#define CPUFREQ_SYSFS_ROOT "/sys"
#endif

#define CPUFREQ_GOV_SCHEDUTIL    "schedutil"
#define CPUFREQ_GOV_PERFORMANCE  "performance"
#define CPUFREQ_GOV_CONSERVATIVE "conservative"

#define CPUFREQ_MAX_POLICIES 4
#define CPUFREQ_MAX_FREQS    64
#define CPUFREQ_MAX_GPU_DEVS 4
#define CPUFREQ_DIR_MAX      384
#define CPUFREQ_PATH_MAX     512
#define CPUFREQ_BUF_MAX      32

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
	char dir[CPUFREQ_DIR_MAX];
	unsigned long freqs[CPUFREQ_MAX_FREQS];
	int count;
} CpuFreqPolicy;

typedef struct {
	char dir[CPUFREQ_DIR_MAX];
	unsigned long min_freq;
	unsigned long max_freq;
} CpuFreqGpuDev;

static inline void cpufreq_write_str(const char *dir, const char *attr, const char *value) {
	char path[CPUFREQ_PATH_MAX];
	char buf[CPUFREQ_BUF_MAX];
	int n = snprintf(path, sizeof(path), "%s/%s", dir, attr);
	if (n < 0 || n >= (int)sizeof(path)) return;

	snprintf(buf, sizeof(buf), "%s\n", value);
	putFile(path, buf);
}

static inline void cpufreq_write_ulong(const char *dir, const char *attr, unsigned long value) {
	char buf[CPUFREQ_BUF_MAX];
	snprintf(buf, sizeof(buf), "%lu", value);
	cpufreq_write_str(dir, attr, buf);
}

// Parse whitespace-separated frequencies from a sysfs *_available_frequencies
// file into a deduplicated, ascending-sorted array.
static inline int cpufreq_read_freqs(const char *path, unsigned long *out, int max_count) {
	FILE *fp = fopen(path, "r");
	if (!fp) return 0;

	int count = 0;
	unsigned long freq;
	while (count < max_count && fscanf(fp, "%lu", &freq) == 1) {
		int duplicate = 0;
		for (int i = 0; i < count; i++) {
			if (out[i] == freq) {
				duplicate = 1;
				break;
			}
		}
		if (duplicate) continue;

		int pos = count++;
		while (pos > 0 && out[pos - 1] > freq) {
			out[pos] = out[pos - 1];
			pos--;
		}
		out[pos] = freq;
	}

	fclose(fp);
	return count;
}

// Resolve and cache the sysfs directory and frequency table for policy_id.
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
	memset(entry, 0, sizeof(*entry));
	entry->id = policy_id;

	for (int i = 0; i < 2; i++) {
		char dir[CPUFREQ_DIR_MAX];
		if (i == 0) {
			snprintf(dir, sizeof(dir), CPUFREQ_SYSFS_ROOT "/devices/system/cpu/cpufreq/policy%d", policy_id);
		} else {
			snprintf(dir, sizeof(dir), CPUFREQ_SYSFS_ROOT "/devices/system/cpu/cpu%d/cpufreq", policy_id);
		}

		char avail_path[CPUFREQ_PATH_MAX];
		snprintf(avail_path, sizeof(avail_path), "%s/scaling_available_frequencies", dir);

		int count = cpufreq_read_freqs(avail_path, entry->freqs, CPUFREQ_MAX_FREQS);
		if (count > 0) {
			memcpy(entry->dir, dir, sizeof(entry->dir));
			entry->count = count;
			return entry;
		}
	}

	return NULL;
}

static inline void cpufreq_apply(const CpuFreqPolicy *policy, const char *governor, unsigned long max_freq) {
	cpufreq_write_str(policy->dir, "scaling_governor", governor);
	cpufreq_write_ulong(policy->dir, "scaling_min_freq", policy->freqs[0]);
	cpufreq_write_ulong(policy->dir, "scaling_max_freq", max_freq);
}

// Configure a CPU cpufreq policy with a relative ceiling (max, second_max, or mid).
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

// Configure a CPU cpufreq policy capped at target_khz if listed in
// scaling_available_frequencies, otherwise fall back to the midpoint frequency.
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

static inline int cpufreq_scan_gpu_devs(CpuFreqGpuDev *devs, int max_devs) {
	const char *devfreq_root = CPUFREQ_SYSFS_ROOT "/class/devfreq";
	DIR *dir = opendir(devfreq_root);
	if (!dir) return 0;

	int count = 0;
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL && count < max_devs) {
		if (!strstr(ent->d_name, "gpu")) continue;

		char dev_dir[CPUFREQ_DIR_MAX];
		int n = snprintf(dev_dir, sizeof(dev_dir), "%s/%s", devfreq_root, ent->d_name);
		if (n < 0 || n >= (int)sizeof(dev_dir)) continue;

		char min_path[CPUFREQ_PATH_MAX];
		char avail_path[CPUFREQ_PATH_MAX];
		snprintf(min_path, sizeof(min_path), "%s/min_freq", dev_dir);
		snprintf(avail_path, sizeof(avail_path), "%s/available_frequencies", dev_dir);
		if (access(min_path, W_OK) != 0) continue;

		unsigned long freqs[CPUFREQ_MAX_FREQS];
		int nfreqs = cpufreq_read_freqs(avail_path, freqs, CPUFREQ_MAX_FREQS);
		if (nfreqs <= 0) continue;

		memcpy(devs[count].dir, dev_dir, sizeof(devs[count].dir));
		devs[count].min_freq = freqs[0];
		devs[count].max_freq = freqs[nfreqs - 1];
		count++;
	}

	closedir(dir);
	return count;
}

// Pin min_freq on every writable /sys/class/devfreq/*gpu* device to its
// lowest or highest available frequency.
static inline void cpufreq_set_gpu_floor(CpuFreqGpuFloor floor) {
	static CpuFreqGpuDev devs[CPUFREQ_MAX_GPU_DEVS];
	static int count = 0;
	static int scanned = 0;

	if (!scanned) {
		count = cpufreq_scan_gpu_devs(devs, CPUFREQ_MAX_GPU_DEVS);
		scanned = 1;
	}

	for (int i = 0; i < count; i++) {
		unsigned long freq = (floor == CPUFREQ_GPU_MAX) ? devs[i].max_freq : devs[i].min_freq;
		cpufreq_write_ulong(devs[i].dir, "min_freq", freq);
	}
}

#endif
