#pragma once
#include <cstring>

namespace jira_logic {
inline bool matchesCategory(const char* category, unsigned filter) {
  if (filter == 0) return true;
  if (!category) category = "";
  if (filter == 1) return std::strcmp(category, "new") == 0;
  if (filter == 2) return std::strcmp(category, "indeterminate") == 0 ||
                          std::strcmp(category, "in-flight") == 0;
  return std::strcmp(category, "done") == 0 || std::strcmp(category, "completed") == 0;
}
inline bool nextPage(bool isLast, const char* next, const char* previous,
                     unsigned pages, unsigned maxPages, unsigned count, unsigned maxIssues) {
  return !isLast && next && *next && (!previous || std::strcmp(next, previous)) &&
         pages < maxPages && count < maxIssues;
}
inline unsigned fairPageSize(unsigned configured, unsigned capacity, unsigned boards) {
  if (!boards) return configured;
  unsigned share=capacity/boards;
  if (!share) share=1;
  return configured<share ? configured : share;
}
inline bool retryable(int status) { return status == 429 || status == 503; }
inline bool authenticationFailure(int status) { return status == 401 || status == 403; }
template<class GetKey>
int findIssue(unsigned count, const char* key, GetKey getKey) {
  if (!key || !*key) return -1;
  for (unsigned i=0; i<count; ++i) if (std::strcmp(getKey(i), key) == 0) return i;
  return -1;
}
}
