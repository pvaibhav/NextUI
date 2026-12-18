#ifndef CPUFREQ_H
#define CPUFREQ_H

#include <stdio.h>
#include <string.h>
#include "utils.h"

typedef enum { CPUFREQ_MAX, CPUFREQ_SECOND_MAX, CPUFREQ_MID, CPUFREQ_TARGET_OR_MID } CpuFreqCap;

static int cpufreq_apply_policy(const char *policy_path, const char *governor, CpuFreqCap cap, unsigned long target_khz) {
	static struct { char path[96]; unsigned long freqs[64]; int count; } cache[4];
	static int cache_count = 0;

	int idx = -1;
	for (int i = 0; i < cache_count; i++)
		if (strcmp(cache[i].path, policy_path) == 0) { idx = i; break; }

	if (idx < 0) {
		if (cache_count >= 4) return 0;
		char avail_path[160];
		snprintf(avail_path, sizeof(avail_path), "%s/scaling_available_frequencies", policy_path);
		FILE *fp = fopen(avail_path, "r");
		if (!fp) return 0;

		unsigned long parsed[64], val;
		int n = 0;
		while (n < 64 && fscanf(fp, "%lu", &val) == 1) {
			int dup = 0;
			for (int j = 0; j < n; j++) if (parsed[j] == val) { dup = 1; break; }
			if (dup) continue;
			int j = n++;
			while (j > 0 && parsed[j - 1] > val) { parsed[j] = parsed[j - 1]; j--; }
			parsed[j] = val;
		}
		fclose(fp);
		if (n == 0) return 0;

		idx = cache_count++;
		snprintf(cache[idx].path, sizeof(cache[idx].path), "%s", policy_path);
		memcpy(cache[idx].freqs, parsed, (size_t)n * sizeof(parsed[0]));
		cache[idx].count = n;
	}

	const unsigned long *f = cache[idx].freqs;
	int n = cache[idx].count;
	unsigned long hi = f[n - 1];
	if (cap == CPUFREQ_SECOND_MAX) hi = (n >= 2) ? f[n - 2] : f[0];
	else if (cap == CPUFREQ_MID || cap == CPUFREQ_TARGET_OR_MID) {
		hi = f[(n - 1) / 2];
		if (cap == CPUFREQ_TARGET_OR_MID)
			for (int i = 0; i < n; i++) if (f[i] == target_khz) { hi = target_khz; break; }
	}

	char path[160], buf[32];
	snprintf(path, sizeof(path), "%s/scaling_governor", policy_path);
	snprintf(buf, sizeof(buf), "%s\n", governor);
	putFile(path, buf);
	snprintf(path, sizeof(path), "%s/scaling_min_freq", policy_path);
	snprintf(buf, sizeof(buf), "%lu\n", f[0]);
	putFile(path, buf);
	snprintf(path, sizeof(path), "%s/scaling_max_freq", policy_path);
	snprintf(buf, sizeof(buf), "%lu\n", hi);
	putFile(path, buf);
	return 1;
}

#endif
