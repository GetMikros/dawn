// Copyright 2026 The Dawn & Tint Authors
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice, this
//    list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// 3. Neither the name of the copyright holder nor the names of its
//    contributors may be used to endorse or promote products derived from
//    this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#ifndef SRC_DAWN_NATIVE_VULKAN_MIKROSHANDLE_H_
#define SRC_DAWN_NATIVE_VULKAN_MIKROSHANDLE_H_

#include <cstdint>
#include <utility>

#include "src/utils/non_copyable.h"
#include "src/utils/platform.h"

#if DAWN_PLATFORM_IS(MIKROS)

#include <mikros/syscalls.h>

namespace dawn::native::vulkan {

// The flag of the rights argument of `handle_duplicate` that makes the duplicate keep all the
// rights of the original.
inline constexpr uint32_t kMikrosSameRights = 1u << 31;

// A kernel handle of Mikros (a `mikros_handle_t`) that it owns and closes, as SystemHandle does for
// the file descriptors of other systems. The handle 0 is not a handle.
class MikrosHandle : public NonCopyable {
  public:
    MikrosHandle() = default;
    ~MikrosHandle() { Close(); }

    MikrosHandle(MikrosHandle&& other) noexcept : mHandle(other.Detach()) {}
    MikrosHandle& operator=(MikrosHandle&& other) noexcept {
        if (this != &other) {
            Close();
            mHandle = other.Detach();
        }
        return *this;
    }

    // Takes ownership of `handle`.
    static MikrosHandle Acquire(uint32_t handle) {
        MikrosHandle result;
        result.mHandle = handle;
        return result;
    }

    // Makes a duplicate of `handle` that has all of its rights and that the result owns, which is
    // not valid when the kernel refuses (`handle` is not a handle or cannot be duplicated).
    static MikrosHandle Duplicate(uint32_t handle) {
        uint32_t duplicate = 0;
        if (handle == 0 || mikros_handle_duplicate(handle, kMikrosSameRights, &duplicate) != 0) {
            return MikrosHandle();
        }
        return Acquire(duplicate);
    }

    bool IsValid() const { return mHandle != 0; }
    uint32_t Get() const { return mHandle; }

    // Gives up the ownership: the caller closes the handle.
    uint32_t Detach() { return std::exchange(mHandle, 0u); }

    void Close() {
        if (mHandle != 0) {
            mikros_handle_close(mHandle);
            mHandle = 0;
        }
    }

  private:
    uint32_t mHandle = 0;
};

}  // namespace dawn::native::vulkan

#endif  // DAWN_PLATFORM_IS(MIKROS)

#endif  // SRC_DAWN_NATIVE_VULKAN_MIKROSHANDLE_H_
