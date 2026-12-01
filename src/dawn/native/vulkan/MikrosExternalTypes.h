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

#ifndef SRC_DAWN_NATIVE_VULKAN_MIKROSEXTERNALTYPES_H_
#define SRC_DAWN_NATIVE_VULKAN_MIKROSEXTERNALTYPES_H_

#include <cstdint>

#include "src/dawn/common/vulkan_platform.h"

namespace dawn::native::vulkan {

// Dawn's own copy of the definitions of the Vulkan extensions VK_MIKROS_external_memory_handle and
// VK_MIKROS_external_semaphore_handle of the Mikros operating system, which share kernel handles
// (a `mikros_handle_t`, a uint32_t) between processes where the `_fd` extensions share file
// descriptors. The Vulkan headers of Mikros have them, but the ones of other builds of Dawn do not,
// and the types here have names that cannot clash with those of a header that has them. The values
// are those of the registry of Mikros's Vulkan headers and of its Mesa driver.
//
// The structures keep the layout of the extensions' structures, so that they can be passed to the
// driver as they are. Only the parts that Dawn uses are here.

inline constexpr char kMikrosExternalMemoryHandleExtensionName[] =
    "VK_MIKROS_external_memory_handle";
inline constexpr char kMikrosExternalSemaphoreHandleExtensionName[] =
    "VK_MIKROS_external_semaphore_handle";

// VkStructureType values.
inline constexpr VkStructureType kStructureTypeImportMemoryHandleInfoMikros =
    static_cast<VkStructureType>(1009000000);
inline constexpr VkStructureType kStructureTypeImportSemaphoreHandleInfoMikros =
    static_cast<VkStructureType>(1009001000);
inline constexpr VkStructureType kStructureTypeSemaphoreGetHandleInfoMikros =
    static_cast<VkStructureType>(1009001001);

// VkExternalMemoryHandleTypeFlagBits values: a token that names the buffer of a driver's render
// device, and a memory object.
inline constexpr VkExternalMemoryHandleTypeFlagBits kExternalMemoryHandleTypeTokenMikros =
    static_cast<VkExternalMemoryHandleTypeFlagBits>(0x10000000);
inline constexpr VkExternalMemoryHandleTypeFlagBits kExternalMemoryHandleTypeMemoryObjectMikros =
    static_cast<VkExternalMemoryHandleTypeFlagBits>(0x20000000);

// VkExternalSemaphoreHandleTypeFlagBits value: a kernel timeline.
inline constexpr VkExternalSemaphoreHandleTypeFlagBits kExternalSemaphoreHandleTypeTimelineMikros =
    static_cast<VkExternalSemaphoreHandleTypeFlagBits>(0x10000000);

// VkImportMemoryHandleInfoMIKROS
struct ImportMemoryHandleInfoMikros {
    VkStructureType sType;
    const void* pNext;
    VkExternalMemoryHandleTypeFlagBits handleType;
    uint32_t handle;
};

// VkImportSemaphoreHandleInfoMIKROS
struct ImportSemaphoreHandleInfoMikros {
    VkStructureType sType;
    const void* pNext;
    VkSemaphore semaphore;
    VkSemaphoreImportFlags flags;
    VkExternalSemaphoreHandleTypeFlagBits handleType;
    uint32_t handle;
};

// VkSemaphoreGetHandleInfoMIKROS
struct SemaphoreGetHandleInfoMikros {
    VkStructureType sType;
    const void* pNext;
    VkSemaphore semaphore;
    VkExternalSemaphoreHandleTypeFlagBits handleType;
};

// The commands of VK_MIKROS_external_semaphore_handle.
using PFN_vkImportSemaphoreHandleMIKROS =
    VkResult(VKAPI_PTR*)(VkDevice device, const ImportSemaphoreHandleInfoMikros* pImportInfo);
using PFN_vkGetSemaphoreHandleMIKROS = VkResult(VKAPI_PTR*)(VkDevice device,
                                                            const SemaphoreGetHandleInfoMikros* pInfo,
                                                            uint32_t* pHandle);

// Where the header of Mikros's Vulkan headers is in the build as well, the layouts must agree.
#ifdef VK_MIKROS_external_memory_handle
static_assert(sizeof(ImportMemoryHandleInfoMikros) == sizeof(VkImportMemoryHandleInfoMIKROS));
static_assert(static_cast<int>(kStructureTypeImportMemoryHandleInfoMikros) ==
              static_cast<int>(VK_STRUCTURE_TYPE_IMPORT_MEMORY_HANDLE_INFO_MIKROS));
static_assert(static_cast<int>(kExternalMemoryHandleTypeMemoryObjectMikros) ==
              static_cast<int>(VK_EXTERNAL_MEMORY_HANDLE_TYPE_MEMORY_OBJECT_BIT_MIKROS));
static_assert(static_cast<int>(kExternalMemoryHandleTypeTokenMikros) ==
              static_cast<int>(VK_EXTERNAL_MEMORY_HANDLE_TYPE_TOKEN_BIT_MIKROS));
#endif  // VK_MIKROS_external_memory_handle
#ifdef VK_MIKROS_external_semaphore_handle
static_assert(sizeof(ImportSemaphoreHandleInfoMikros) ==
              sizeof(VkImportSemaphoreHandleInfoMIKROS));
static_assert(sizeof(SemaphoreGetHandleInfoMikros) == sizeof(VkSemaphoreGetHandleInfoMIKROS));
static_assert(static_cast<int>(kStructureTypeImportSemaphoreHandleInfoMikros) ==
              static_cast<int>(VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_HANDLE_INFO_MIKROS));
static_assert(static_cast<int>(kStructureTypeSemaphoreGetHandleInfoMikros) ==
              static_cast<int>(VK_STRUCTURE_TYPE_SEMAPHORE_GET_HANDLE_INFO_MIKROS));
static_assert(static_cast<int>(kExternalSemaphoreHandleTypeTimelineMikros) ==
              static_cast<int>(VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_TIMELINE_BIT_MIKROS));
#endif  // VK_MIKROS_external_semaphore_handle

}  // namespace dawn::native::vulkan

#endif  // SRC_DAWN_NATIVE_VULKAN_MIKROSEXTERNALTYPES_H_
