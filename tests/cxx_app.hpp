// Before each file of a C++ app built for the PC (tests/extra_host.py, bitchat_host.mjs): the header as C, and the test's random numbers.
#include <stdint.h>
extern "C" {
#include "app/userapp.h"
extern const AppDef_t APP_USER;
int test_random(int n);
}
#define Random test_random
