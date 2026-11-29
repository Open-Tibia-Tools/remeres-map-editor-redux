#ifndef RME_STARTUP_FORMATTERS_H_
#define RME_STARTUP_FORMATTERS_H_

#include <vector>

#include <wx/colour.h>

#include "io/iomap_otbm.h"
#include "ui/welcome/startup_types.h"

class ClientVersion;

std::vector<StartupInfoField> BuildStartupMapFields(const OTBMStartupPeekResult* info, const ClientVersion* compared_client = nullptr);
std::vector<StartupInfoField> BuildStartupClientFields(ClientVersion* client, const OTBMStartupPeekResult* compared_map = nullptr);
wxString FormatStartupClientPath(const wxString& full_path);

#endif
