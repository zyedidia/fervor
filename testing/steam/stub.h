#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#if defined(_WIN32) && defined(STUB_BUILD)
#define STUB_API __declspec(dllexport)
#elif defined(_WIN32)
#define STUB_API __declspec(dllimport)
#else
#define STUB_API __attribute__((visibility("default")))
#endif

constexpr uint64_t STUB_USER = 1;
constexpr uint64_t STUB_OTHER = 2;

// Returns the calls since the last time, each followed by a space.
STUB_API std::string stubTakeCalls();
STUB_API uint64_t stubGetLastCall();
STUB_API void stubSetOwner(uint64_t id);
// Makes calls fail immediately.
STUB_API void stubSetRejecting(bool value);

// Queues an event, or the result of a call. A result without data is a failure.
STUB_API void stubSend(int type, const void *data, size_t size);
STUB_API void stubComplete(uint64_t call, int type, const void *data, size_t size);

template <typename T>
void stubSend(int type, const T &data) { stubSend(type, &data, sizeof(T)); }
template <typename T>
void stubComplete(uint64_t call, int type, const T &data) { stubComplete(call, type, &data, sizeof(T)); }
