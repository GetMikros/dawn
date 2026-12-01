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

#include "src/dawn/native/vulkan/external_semaphore/SemaphoreServiceImplementationMikros.h"

#include <limits>
#include <utility>

#include "src/dawn/native/vulkan/BackendVk.h"
#include "src/dawn/native/vulkan/DeviceVk.h"
#include "src/dawn/native/vulkan/MikrosExternalTypes.h"
#include "src/dawn/native/vulkan/MikrosHandle.h"
#include "src/dawn/native/vulkan/PhysicalDeviceVk.h"
#include "src/dawn/native/vulkan/UtilsVulkan.h"
#include "src/dawn/native/vulkan/VulkanError.h"
#include "src/dawn/native/vulkan/external_semaphore/SemaphoreServiceImplementation.h"
#include "src/utils/platform.h"

namespace dawn::native::vulkan::external_semaphore {

#if DAWN_PLATFORM_IS(MIKROS)

namespace {

// An ExternalSemaphoreHandle is an int, and the handles of Mikros are positive numbers, which the
// kernel makes from an index and a generation, far below the largest int.
constexpr uint32_t kLargestHandle = static_cast<uint32_t>(std::numeric_limits<int>::max());

bool IsHandleNumber(ExternalSemaphoreHandle handle) {
    return handle > 0;
}

}  // namespace

class ServiceImplementationMikros : public ServiceImplementation {
  public:
    explicit ServiceImplementationMikros(Device* device)
        : ServiceImplementation(device),
          mSupported(CheckSupport(device->GetDeviceInfo(),
                                  ToBackend(device->GetPhysicalDevice())->GetVkPhysicalDevice(),
                                  device->fn)) {}

    ~ServiceImplementationMikros() override = default;

    static bool CheckSupport(const VulkanDeviceInfo& deviceInfo,
                             VkPhysicalDevice physicalDevice,
                             const VulkanFunctions& fn) {
        if (!deviceInfo.HasExt(DeviceExt::ExternalSemaphoreMikrosHandle) ||
            !deviceInfo.HasExt(DeviceExt::TimelineSemaphore) ||
            !deviceInfo.timelineSemaphoreFeatures.timelineSemaphore) {
            return false;
        }

        // The handle type is only valid for timeline semaphores.
        VkSemaphoreTypeCreateInfo typeInfo;
        typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        typeInfo.pNext = nullptr;
        typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        typeInfo.initialValue = 0;

        VkPhysicalDeviceExternalSemaphoreInfoKHR semaphoreInfo;
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO_KHR;
        semaphoreInfo.pNext = &typeInfo;
        semaphoreInfo.handleType = kExternalSemaphoreHandleTypeTimelineMikros;

        VkExternalSemaphorePropertiesKHR semaphoreProperties;
        semaphoreProperties.sType = VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES_KHR;
        semaphoreProperties.pNext = nullptr;

        fn.GetPhysicalDeviceExternalSemaphoreProperties(physicalDevice, &semaphoreInfo,
                                                        &semaphoreProperties);

        VkFlags requiredFlags = VK_EXTERNAL_SEMAPHORE_FEATURE_EXPORTABLE_BIT_KHR |
                                VK_EXTERNAL_SEMAPHORE_FEATURE_IMPORTABLE_BIT_KHR;

        return IsSubset(requiredFlags, semaphoreProperties.externalSemaphoreFeatures);
    }

    bool Supported() override { return mSupported; }

    // The semaphores that this service shares are always timelines.
    bool IsTimeline() const override { return true; }

    // Given the handle of a kernel timeline, makes a VkSemaphore with it as its payload. The
    // timeline stays shared with its other users.
    ResultOrError<VkSemaphore> ImportSemaphore(ExternalSemaphoreHandle handle) override {
        DAWN_INVALID_IF(!IsHandleNumber(handle), "Importing a semaphore with an invalid handle.");

        VkSemaphoreTypeCreateInfo typeInfo;
        typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        typeInfo.pNext = nullptr;
        typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        typeInfo.initialValue = 0;

        VkSemaphore semaphore = VK_NULL_HANDLE;
        VkSemaphoreCreateInfo info;
        info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        info.pNext = &typeInfo;
        info.flags = 0;

        DAWN_TRY(CheckVkSuccess(
            mDevice->fn.CreateSemaphore(mDevice->GetVkDevice(), &info, nullptr, &*semaphore),
            "vkCreateSemaphore"));

        // A successful import takes the ownership of the handle that it is given, so it is given a
        // duplicate. A failed import leaves it with the caller, which closes it.
        MikrosHandle handleCopy = MikrosHandle::Duplicate(static_cast<uint32_t>(handle));
        if (!handleCopy.IsValid()) {
            mDevice->fn.DestroySemaphore(mDevice->GetVkDevice(), semaphore, nullptr);
            return DAWN_INTERNAL_ERROR("Duplicating the handle of a semaphore failed.");
        }

        ImportSemaphoreHandleInfoMikros importInfo;
        importInfo.sType = kStructureTypeImportSemaphoreHandleInfoMikros;
        importInfo.pNext = nullptr;
        importInfo.semaphore = semaphore;
        // A timeline has no temporary import: it keeps its payload, which is the counter of the
        // timeline that the handle shares.
        importInfo.flags = 0;
        importInfo.handleType = kExternalSemaphoreHandleTypeTimelineMikros;
        importInfo.handle = handleCopy.Get();

        MaybeError status = CheckVkSuccess(
            mDevice->fn.ImportSemaphoreHandleMIKROS(mDevice->GetVkDevice(), &importInfo),
            "vkImportSemaphoreHandleMIKROS");
        if (status.IsError()) {
            mDevice->fn.DestroySemaphore(mDevice->GetVkDevice(), semaphore, nullptr);
            DAWN_TRY(std::move(status));
        }

        handleCopy.Detach();  // Ownership transferred to the semaphore.
        return semaphore;
    }

    // Makes a timeline semaphore that can be exported later.
    ResultOrError<VkSemaphore> CreateExportableSemaphore() override {
        VkExportSemaphoreCreateInfoKHR exportSemaphoreInfo;
        exportSemaphoreInfo.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO_KHR;
        exportSemaphoreInfo.pNext = nullptr;
        exportSemaphoreInfo.handleTypes = kExternalSemaphoreHandleTypeTimelineMikros;

        // A timeline starts at 0 and its exported handle shares the counter.
        VkSemaphoreTypeCreateInfo typeInfo;
        typeInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        typeInfo.pNext = &exportSemaphoreInfo;
        typeInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        typeInfo.initialValue = 0;

        VkSemaphoreCreateInfo semaphoreCreateInfo;
        semaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        semaphoreCreateInfo.pNext = &typeInfo;
        semaphoreCreateInfo.flags = 0;

        VkSemaphore signalSemaphore;
        DAWN_TRY(
            CheckVkSuccess(mDevice->fn.CreateSemaphore(mDevice->GetVkDevice(), &semaphoreCreateInfo,
                                                       nullptr, &*signalSemaphore),
                           "vkCreateSemaphore"));
        return signalSemaphore;
    }

    // Exports the kernel timeline of a semaphore as a new handle that the caller owns.
    ResultOrError<ExternalSemaphoreHandle> ExportSemaphore(VkSemaphore semaphore) override {
        SemaphoreGetHandleInfoMikros getInfo;
        getInfo.sType = kStructureTypeSemaphoreGetHandleInfoMikros;
        getInfo.pNext = nullptr;
        getInfo.semaphore = semaphore;
        getInfo.handleType = kExternalSemaphoreHandleTypeTimelineMikros;

        uint32_t handle = 0;
        DAWN_TRY(CheckVkSuccess(
            mDevice->fn.GetSemaphoreHandleMIKROS(mDevice->GetVkDevice(), &getInfo, &handle),
            "vkGetSemaphoreHandleMIKROS"));

        MikrosHandle owned = MikrosHandle::Acquire(handle);
        DAWN_INVALID_IF(!owned.IsValid() || handle > kLargestHandle,
                        "vkGetSemaphoreHandleMIKROS returned a handle (%u) that is not valid.",
                        handle);
        return static_cast<ExternalSemaphoreHandle>(owned.Detach());
    }

    // Duplicates a handle of a timeline, with all its rights.
    ExternalSemaphoreHandle DuplicateHandle(ExternalSemaphoreHandle handle) override {
        DAWN_ASSERT(IsHandleNumber(handle));
        MikrosHandle duplicate = MikrosHandle::Duplicate(static_cast<uint32_t>(handle));
        DAWN_ASSERT(duplicate.IsValid());
        return static_cast<ExternalSemaphoreHandle>(duplicate.Detach());
    }

    void CloseHandle(ExternalSemaphoreHandle handle) override {
        if (!IsHandleNumber(handle)) {
            return;
        }
        MikrosHandle::Acquire(static_cast<uint32_t>(handle)).Close();
    }

  private:
    const bool mSupported;
};

std::unique_ptr<ServiceImplementation> CreateMikrosHandleService(Device* device) {
    return std::make_unique<ServiceImplementationMikros>(device);
}

bool CheckMikrosHandleSupport(const VulkanDeviceInfo& deviceInfo,
                              VkPhysicalDevice physicalDevice,
                              const VulkanFunctions& fn) {
    return ServiceImplementationMikros::CheckSupport(deviceInfo, physicalDevice, fn);
}

#else  // DAWN_PLATFORM_IS(MIKROS)

std::unique_ptr<ServiceImplementation> CreateMikrosHandleService(Device* device) {
    return nullptr;
}

bool CheckMikrosHandleSupport(const VulkanDeviceInfo& deviceInfo,
                              VkPhysicalDevice physicalDevice,
                              const VulkanFunctions& fn) {
    return false;
}

#endif  // DAWN_PLATFORM_IS(MIKROS)

}  // namespace dawn::native::vulkan::external_semaphore
