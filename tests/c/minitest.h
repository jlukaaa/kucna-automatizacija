#ifndef MINITEST_H
#define MINITEST_H

#include <stdio.h>
#include <string.h>

static int mt_checks = 0;
static int mt_failed = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    mt_checks++;                                                       \
    if (!(cond)) {                                                     \
      mt_failed++;                                                     \
      printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
    }                                                                  \
  } while (0)

#define CHECK_EQ(expected, actual)                                     \
  do {                                                                 \
    long long e_ = (long long)(expected), a_ = (long long)(actual);    \
    mt_checks++;                                                       \
    if (e_ != a_) {                                                    \
      mt_failed++;                                                     \
      printf("  FAIL %s:%d: ocekivano %lld, dobijeno %lld (%s)\n",     \
             __FILE__, __LINE__, e_, a_, #actual);                     \
    }                                                                  \
  } while (0)

#define CHECK_NEAR(expected, actual, tol)                              \
  do {                                                                 \
    long long e_ = (long long)(expected), a_ = (long long)(actual);    \
    long long d_ = e_ > a_ ? e_ - a_ : a_ - e_;                        \
    mt_checks++;                                                       \
    if (d_ > (long long)(tol)) {                                       \
      mt_failed++;                                                     \
      printf("  FAIL %s:%d: ocekivano %lld +-%lld, dobijeno %lld\n",   \
             __FILE__, __LINE__, e_, (long long)(tol), a_);            \
    }                                                                  \
  } while (0)

#define CHECK_STR(expected, actual)                                    \
  do {                                                                 \
    const char *e_ = (expected), *a_ = (actual);                       \
    mt_checks++;                                                       \
    if (strcmp(e_, a_) != 0) {                                         \
      mt_failed++;                                                     \
      printf("  FAIL %s:%d: ocekivano \"%s\", dobijeno \"%s\"\n",      \
             __FILE__, __LINE__, e_, a_);                              \
    }                                                                  \
  } while (0)

#define MT_RESULT()                                                    \
  (printf("%d provjera, %d palo\n", mt_checks, mt_failed),             \
   mt_failed ? 1 : 0)

#endif /* MINITEST_H */
