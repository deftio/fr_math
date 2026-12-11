/* arduino_host.h - just enough of the Arduino API to build and run the
 * example sketches on the host (make test-sketches).
 *
 *   c++ -include tests/arduino_host.h -x c++ sketch.ino ...
 *
 * Serial.print/println write to stdout; F() is a no-op; main() calls
 * setup() once and loop() once. This catches sketches that no longer
 * compile against the library (2.0.13 shipped one calling a function
 * removed in 2.0.1) and lets make check their printed results.
 */
#ifndef FR_ARDUINO_HOST_H
#define FR_ARDUINO_HOST_H
#include <stdio.h>
#include <stddef.h>

#define F(s) (s)

struct FrHostSerial {
    void begin(long) {}
    operator bool() const { return true; }
    size_t print(const char *s) { return (size_t)printf("%s", s); }
    size_t print(char c) { return (size_t)printf("%c", c); }
    size_t print(double v) { return (size_t)printf("%.2f", v); }
    template <typename T> size_t print(T v) { return (size_t)printf("%lld", (long long)v); }
    size_t println() { return (size_t)printf("\n"); }
    template <typename T> size_t println(T v) { size_t n = print(v); return n + println(); }
};
static FrHostSerial Serial;

void setup();
void loop();
int main() { setup(); loop(); return 0; }

#endif
