#include <windows.h>
#include <iostream>
#include <string>
#include <fstream>

// Simple helper to execute shell commands
void RunCommand(std::string cmd) {
    std::cout << "[CMD] " << cmd << std::endl;
    system(cmd.c_str());
}

bool IsAdmin() {
    BOOL fIsRunAsAdmin = FALSE;
    PSID pAdminSID = NULL;
    if (AllocateAndInitializeSid(NULL, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &pAdminSID)) {
        if (!CheckTokenMembership(NULL, pAdminSID, &fIsRunAsAdmin)) {
            fIsRunAsAdmin = FALSE;
        }
        FreeSid(pAdminSID);
    }
    return fIsRunAsAdmin;
}

int main() {
    std::cout << "=== Hypervisor DMA Setup Tool ===" << std::endl;

    if (!IsAdmin()) {
        std::cout << "ERROR: Please run as Administrator." << std::endl;
        std::cin.get();
        return 1;
    }

    // 1. Detect Hardware
    DWORD totalCores = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (totalCores == 0) {
        std::cout << "Error: Could not detect CPU count." << std::endl;
        return 1;
    }

    DWORD windowsCores = totalCores - 1; // Reserve 1 for Cheat
    DWORD hiddenCoreID = totalCores - 1; // 0-indexed, so last one is N-1

    std::cout << "[CPU] Detected " << totalCores << " Physical Cores." << std::endl;
    std::cout << "[CFG] Windows will use: " << windowsCores << " cores." << std::endl;
    std::cout << "[CFG] Hidden DMA Core:  #" << hiddenCoreID << std::endl;

    // 2. Configure Boot (Hide the core from OS)
    std::string bcdCmd = "bcdedit /set numproc " + std::to_string(windowsCores);
    RunCommand(bcdCmd);
    RunCommand("bcdedit /set testsigning on"); // Required for self-signed driver

    // 3. Save Config to Registry (For Driver)
    // The Driver cannot use GetActiveProcessorCount to find the hidden core 
    // because Windows won't report it after reboot! It MUST read this key.
    HKEY hKey;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\HyperVisorConfig", 0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        RegSetValueExA(hKey, "HiddenCoreID", 0, REG_DWORD, (const BYTE*)&hiddenCoreID, sizeof(hiddenCoreID));
        RegSetValueExA(hKey, "TotalCores", 0, REG_DWORD, (const BYTE*)&totalCores, sizeof(totalCores));
        RegCloseKey(hKey);
        std::cout << "[REG] Saved configuration to HKLM\\SOFTWARE\\HyperVisorConfig" << std::endl;
    }

    // 4. Save Config to File (For User/Overlay)
    std::ofstream cfg("C:\\HyperVisorConfig.txt");
    if (cfg.is_open()) {
        cfg << "TotalCores=" << totalCores << "\n";
        cfg << "HiddenCoreID=" << hiddenCoreID << "\n";
        cfg << "WindowsCores=" << windowsCores << "\n";
        cfg.close();
        std::cout << "[FILE] Saved backup to C:\\HyperVisorConfig.txt" << std::endl;
    }

    // 5. Install Service
    std::cout << "5. Installing Hypervisor Service..." << std::endl;
    // Delete old if exists
    RunCommand("sc stop hVmm");
    RunCommand("sc delete hVmm");
    
    // Create new
    std::string driverPath = "C:\\HyperVisorProject\\x64\\Debug\\HyperVisor.sys";
    std::string createService = "sc create hVmm type= kernel binPath= \"" + driverPath + "\"";
    RunCommand(createService);
    RunCommand("sc config hVmm start= boot"); // Start early to capture core

    std::cout << "\n=== SETUP COMPLETE ===" << std::endl;
    std::cout << "1. Verify C:\\HyperVisorProject\\x64\\Debug\\HyperVisor.sys exists." << std::endl;
    std::cout << "2. RESTART your computer." << std::endl;
    std::cout << "   - Windows will boot with " << windowsCores << " cores." << std::endl;
    std::cout << "   - The Driver will wake up Core " << hiddenCoreID << "." << std::endl;
    
    std::cin.get();
    return 0;
}
