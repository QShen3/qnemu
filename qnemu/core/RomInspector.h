/*
 *  Copyright [2026] <qazxdrcssc2006@163.com>
 */

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "qnemu/core/RomMetadata.h"

namespace qnemu
{

struct RomProbeResult
{
    bool valid = false;
    RomMetadata metadata;
    std::string error;
};

/**
 * Platform-specific ROM recognizer and metadata reader.
 *
 * The library scans files and archives through this interface instead of
 * knowing cartridge header layouts itself.  Future consoles implement and
 * register their own inspector; the GameLibrary model, filtering, hash cache
 * and archive handling stay unchanged.
 */
class RomInspector
{
public:
    virtual ~RomInspector() = default;

    /// Lowercase file extensions without the leading dot, e.g. "gb".
    virtual std::vector<std::string> extensions() const = 0;

    /// True when a plain file with this lowercase extension can be inspected.
    virtual bool supportsExtension(std::string_view extension) const = 0;

    /// Classification used for missing/unreadable files based on suffix alone.
    virtual PlatformId platformForExtension(std::string_view extension) const = 0;

    virtual RomProbeResult inspectFile(const std::string& path) const = 0;
    virtual RomProbeResult inspectBuffer(const std::vector<uint8_t>& data) const = 0;

    /**
     * Cheap content check used to route a buffer that has no usable file name.
     *
     * Inspectors with a strict format signature (for example the iNES magic)
     * override this; the default never matches, so extension routing stays
     * authoritative for everything else.
     */
    virtual bool matchesBuffer(const std::vector<uint8_t>& /*data*/) const
    {
        return false;
    }
};

}  // namespace qnemu
