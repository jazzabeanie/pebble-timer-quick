// Unit tests for the default settings. settings.c is #included and built in
// the aplite configuration, which leaves out the AppMessage sync code.
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>

#include "settings.c"

// Empty persistence: a fresh install
int32_t persist_read_int(const uint32_t key) { return 0; }
status_t persist_write_int(const uint32_t key, const int32_t value) { return S_SUCCESS; }
int persist_write_data(const uint32_t key, const void *data, const size_t size) { return (int)size; }
bool persist_exists(const uint32_t key) { return false; }
int persist_read_data(const uint32_t key, void *buffer, const size_t buffer_size) { return 0; }

static void test_voice_naming_on_by_default(void **state) {
  settings_init(NULL);
  assert_true(settings_get_voice_naming_enabled());
}

int main(void) {
  const struct CMUnitTest tests[] = {
    cmocka_unit_test(test_voice_naming_on_by_default),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
