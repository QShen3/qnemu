/* 
 *  Copyright [2022] <qazxdrcssc2006@163.com>
 */

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "qnemu/gb/cartridge/GbCartridge.h"
#include "qnemu/gb/cartridge/mbc/GbMbcFactoryInterface.h"
#include "qnemu/gb/cartridge/mbc/GbMbcInterface.h"
#include "qnemu/gb/const.h"

namespace qnemu
{

constexpr uint8_t nintendoLogoData[] = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D,
    0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E, 0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99,
    0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E,
};

namespace
{

bool isManiMmm01Header(const uint8_t* headerBytes, uint8_t type)
{
    // The later Mani 4 in 1 carts use the MMM01 board but their footer
    // header still declares MBC3 (type $11).  Identify the known menu
    // headers by title and header checksum, like flash-cart dumpers do.
    static constexpr std::pair<std::string_view, uint8_t> knownHeaders[] = {
        {"BOUKENJIMA2 SET", 0x00},
        {"BUBBLEBOBBLE SET", 0xC6},
        {"GANBARUGA SET", 0x90},
        {"RTYPE 2 SET", 0x32},
    };
    if (type != 0x11) {
        return false;
    }
    const char* titleBegin = reinterpret_cast<const char*>(headerBytes + 0x134);
    std::string_view title(titleBegin, 16);
    const std::size_t nul = title.find('\0');
    if (nul != std::string_view::npos) {
        title = title.substr(0, nul);
    }
    uint8_t checksum = 0;
    for (std::size_t i = 0x134; i <= 0x14C; ++i) {
        checksum = static_cast<uint8_t>(checksum - headerBytes[i] - 1);
    }
    if (headerBytes[0x14D] != checksum) {
        return false;
    }
    for (const auto& [knownTitle, knownChecksum] : knownHeaders) {
        if (title == knownTitle && checksum == knownChecksum) {
            return true;
        }
    }
    return false;
}

bool isMmm01Header(const uint8_t* headerBytes)
{
    const uint8_t type = headerBytes[0x147];
    if (!((type >= 0x0B && type <= 0x0D) || isManiMmm01Header(headerBytes, type))) {
        return false;
    }
    for (std::size_t i = 0; i < sizeof(nintendoLogoData); ++i) {
        if (headerBytes[0x104 + i] != nintendoLogoData[i]) {
            return false;
        }
    }
    return true;
}

}  // namespace

const std::map<uint8_t, std::string> licenseCodeMap {
    {0x00, "None"},                  {0x01, "Nintendo R&D1"},         {0x08, "Capcom"},                   {0x09, "hot-b"},
    {0x0A, "jaleco"},                {0x0B, "coconuts"},              {0x0C, "elite systems"},            {0x13, "Electronic Arts"},
    {0x18, "Hudson Soft"},           {0x19, "itc entertainment"},     {0x1A, "yanoman"},                  {0x1D, "clary"},
    {0x1F, "virgin"},                {0x24, "PCM Complete"},          {0x25, "san-x"},                    {0x28, "kotobuki systems"},
    {0x29, "seta"},                  {0x30, "infogrames"},            {0x31, "Nintendo"},                 {0x32, "Bandai"},
    {0x34, "Konami"},                {0x35, "Hector"},                {0x38, "capcom"},                   {0x39, "Banpresto"},
    {0x3C, "*entertainment i"},      {0x3E, "gremlin"},               {0x41, "Ubi Soft"},                 {0x42, "Atlus"},
    {0x44, "Malibu"},                {0x46, "angel"},                 {0x47, "spectrum holoby"},          {0x49, "irem"},
    {0x4A, "virgin"},                {0x4D, "malibu"},                {0x4F, "u.s. gold"},                {0x50, "Absolute"},
    {0x51, "Acclaim"},               {0x52, "Activision"},            {0x53, "American sammy"},           {0x54, "gametek"},
    {0x55, "park place"},            {0x56, "LJN"},                   {0x57, "Matchbox"},                 {0x59, "Milton Bradley"},
    {0x5A, "mindscape"},             {0x5B, "romstar"},               {0x5C, "naxat soft"},               {0x5D, "tradewest"},
    {0x60, "Titus"},                 {0x61, "Virgin"},                {0x67, "Ocean"},                    {0x69, "Electronic Arts"},
    {0x6E, "elite systems"},         {0x6F, "electro brain"},         {0x70, "Infogrames"},               {0x71, "Interplay"},
    {0x72, "Broderbund"},            {0x73, "sculptured"},            {0x75, "the sales curve"},          {0x78, "THQ"},
    {0x79, "Accolade"},              {0x7A, "triffix entertainment"}, {0x7C, "microprose"},               {0x7F, "kemco"},
    {0x80, "misawa"},                {0x83, "lozc"},                  {0x86, "Tokuma Shoten Intermedia"}, {0x8B, "bullet-proof software"},
    {0x8C, "vic tokai"},             {0x8E, "ape"},                   {0x8F, "i'max"},                    {0x91, "Chunsoft"},
    {0x92, "Video system"},          {0x93, "tsuburava"},             {0x95, "Varie"},                    {0x96, "Yonezawa/s'pal"},
    {0x97, "Kaneko"},                {0x99, "arc"},                   {0x9A, "nihon bussan"},             {0x9B, "tecmo"},
    {0x9C, "imagineer"},             {0x9D, "banpresto"},             {0x9F, "nova"},                     {0xA1, "hori electric"},
    {0xA2, "bandai"},                {0xA4, "Konami (Yu-Gi-Oh!)"},    {0xA6, "kawada"},                   {0xA7, "takara"},
    {0xA9, "technos japan"},         {0xAA, "broderbund"},            {0xAC, "toei animation"},           {0xAD, "toho"},
    {0xAF, "namco"},                 {0xB0, "acclaim"},               {0xB1, "ascii or nexoft"},          {0xB2, "bandai"},
    {0xB4, "enix"},                  {0xB6, "hal"},                   {0xB7, "snk"},                      {0xB9, "pony canyon"},
    {0xBA, "*culture brain o"},      {0xBB, "sunsoft"},               {0xBD, "sony imagesoft"},           {0xBF, "sammy"},
    {0xC0, "taito"},                 {0xC2, "kemco"},                 {0xC3, "squaresoft"},               {0xC4, "*tokuma shoten i"},
    {0xC5, "data east"},             {0xC6, "tonkin house"},          {0xC8, "koei"},                     {0xC9, "ufl"},
    {0xCA, "ultra"},                 {0xCB, "vap"},                   {0xCC, "use"},                      {0xCD, "meldac"},
    {0xCE, "*pony canyon or"},       {0xCF, "angel"},                 {0xD0, "taito"},                    {0xD1, "sofel"},
    {0xD2, "quest"},                 {0xD3, "sigma enterprises"},     {0xD4, "ask kodansha"},             {0xD6, "naxat soft"},
    {0xD7, "copya systems"},         {0xD9, "banpresto"},             {0xDA, "tomy"},                     {0xDB, "ljn"},
    {0xDD, "ncs"},                   {0xDE, "human"},                 {0xDF, "altron"},                   {0xE0, "jaleco"},
    {0xE1, "towachiki"},             {0xE2, "uutaka"},                {0xE3, "varie"},                    {0xE5, "epoch"},
    {0xE7, "athena"},                {0xE8, "asmik"},                 {0xE9, "natsume"},                  {0xEA, "king records"},
    {0xEB, "atlus"},                 {0xEC, "epic/sony records"},     {0xEE, "igs"},                      {0xF0, "a wave"},
    {0xF3, "extreme entertainment"}, {0xFF, "ljn"},
};

const std::map<std::string, std::string> newLicenseCodeMap {
    {"00", "None"},                  {"01", "Nintendo R&D1"},   {"08", "Capcom"},         {"13", "Electronic Arts"},
    {"18", "Hudson Soft"},           {"19", "b-ai"},            {"20", "kss"},            {"22", "pow"},
    {"24", "PCM Complete"},          {"25", "san-x"},           {"28", "Kemco Japan"},    {"29", "seta"},
    {"30", "Viacom"},                {"31", "Nintendo"},        {"32", "Bandai"},         {"33", "Ocean/Acclaim"},
    {"34", "Konami"},                {"35", "Hector"},          {"37", "Taito"},          {"38", "Hudson"},
    {"39", "Banpresto"},             {"41", "Ubi Soft"},        {"42", "Atlus"},          {"44", "Malibu"},
    {"46", "angel"},                 {"47", "Bullet-Proof"},    {"49", "irem"},           {"50", "Absolute"},
    {"51", "Acclaim"},               {"52", "Activision"},      {"53", "American sammy"}, {"54", "Konami"},
    {"55", "Hi tech entertainment"}, {"56", "LJN"},             {"57", "Matchbox"},       {"58", "Mattel"},
    {"59", "Milton Bradley"},        {"60", "Titus"},           {"61", "Virgin"},         {"64", "LucasArts"},
    {"67", "Ocean"},                 {"69", "Electronic Arts"}, {"70", "Infogrames"},     {"71", "Interplay"},
    {"72", "Broderbund"},            {"73", "sculptured"},      {"75", "sci"},            {"78", "THQ"},
    {"79", "Accolade"},              {"80", "misawa"},          {"83", "lozc"},           {"86", "Tokuma Shoten Intermedia"},
    {"87", "Tsukuda Original"},      {"91", "Chunsoft"},        {"92", "Video system"},   {"93", "Ocean/Acclaim"},
    {"95", "Varie"},                 {"96", "Yonezawa/s'pal"},  {"97", "Kaneko"},         {"99", "Pack in soft"},
    {"A4", "Konami (Yu-Gi-Oh!)"},
};

GbCartridge::GbCartridge(const GbMbcFactoryInterface& gbMbcFactory) :
    gbMbcFactory(gbMbcFactory)
{
}

GbCartridge::~GbCartridge() = default;

uint8_t GbCartridge::read(uint16_t address) const
{
    return mbc ? mbc->read(address) : 0xFF;
}

void GbCartridge::write(uint16_t address, const uint8_t& value)
{
    if (mbc) {
        mbc->write(address, value);
    }
}

void GbCartridge::step()
{
    if (mbc) {
        mbc->step();
    }
}

void GbCartridge::reset()
{
    if (mbc) {
        mbc->reset();
    }
    gbcCartridge = false;
}

void GbCartridge::load(const char* filePath)
{
    std::ifstream input(filePath, std::ios::in | std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        throw std::runtime_error("Load cartridge file failed!");
    }
    const std::streamsize size = input.tellg();
    if (size < 0) {
        throw std::runtime_error("Load cartridge file failed!");
    }
    input.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(static_cast<std::size_t>(size));
    input.read(reinterpret_cast<char*>(buffer.data()), size);
    if (!input) {
        throw std::runtime_error("Load cartridge file failed!");
    }
    load(buffer);
}

void GbCartridge::load(const std::vector<uint8_t>& buffer)
{
    const std::size_t romSize = buffer.size();
    if (romSize < 0x150) {
        throw std::runtime_error("Cartridge file is not correct!");
    }

    std::vector<uint8_t> rotated;
    if (romSize >= 0x10000 && buffer.at(0x147) >= 0x0B && buffer.at(0x147) <= 0x0D
        && findHeaderOffset(buffer) == 0) {
        // Some MMM01 dumps keep the 32 KiB menu at the start of the file.
        // Move it to the end so it matches the hardware's menu mapping.
        rotated = buffer;
        std::rotate(rotated.begin(), rotated.begin() + 0x8000, rotated.end());
    }
    const std::vector<uint8_t>& romData = rotated.empty() ? buffer : rotated;
    const std::size_t headerOffset = findHeaderOffset(romData);
    if (headerOffset + 0x150 > romData.size()) {
        throw std::runtime_error("Cartridge file is not correct!");
    }
    const size_t romBankCounts = romSize / RomBankSize;
    const bool isGbc = romData.at(headerOffset + 0x143) == 0xC0;

    if (!validate(romData, headerOffset, romSize, isGbc)) {
        throw std::runtime_error("Cartridge file is not correct!");
    }

    // Parse into locals and create the mapper before touching any member, so
    // a rejected ROM or a failed factory call leaves the previous cartridge
    // intact (strong exception guarantee).
    GbCartridgeHeader parsedHeader;
    std::copy_n(romData.begin() + static_cast<std::ptrdiff_t>(headerOffset + 0x134), 16,
        parsedHeader.titleBytes.begin());
    std::string title(reinterpret_cast<const char*>(parsedHeader.titleBytes.data()), 15);
    const std::size_t titleEnd = title.find('\0');
    if (titleEnd != std::string::npos) {
        title.resize(titleEnd);
    }
    parsedHeader.title = title;
    parsedHeader.publisher = getPublisherFromHeader(romData.data() + headerOffset);
    parsedHeader.region = romData.at(headerOffset + 0x14A) == 0 ? "Japan" : "World";
    parsedHeader.oldLicensee = romData.at(headerOffset + 0x14B);
    parsedHeader.newLicensee = {romData.at(headerOffset + 0x144), romData.at(headerOffset + 0x145)};

    const std::size_t ramSizeBytes = getRamSizeFromCartridge(romData.at(headerOffset + 0x149));
    const size_t ramBankCounts = ramSizeBytes == 0x800 ? 1 : ramSizeBytes / RamBankSize;

    uint8_t type = romData.at(headerOffset + 0x147);
    if (headerOffset != 0 && type == 0x11
        && isManiMmm01Header(romData.data() + headerOffset, type)) {
        // The Mani MMM01 menus keep an MBC3 type byte in their footer
        // header; the board itself is an MMM01 without RAM.
        type = 0x0B;
    }
    parsedHeader.cgb = (romData.at(headerOffset + 0x143) & 0x80) != 0;
    parsedHeader.cgbOnly = isGbc;
    parsedHeader.type = type;

    std::vector<std::array<uint8_t, RomBankSize>> romBanks(romBankCounts);
    std::vector<std::array<uint8_t, RamBankSize>> ramBanks(ramBankCounts);
    for (size_t bank = 0; bank < romBankCounts; ++bank) {
        const auto begin = romData.begin() + static_cast<std::ptrdiff_t>(bank * RomBankSize);
        std::copy_n(begin, RomBankSize, romBanks[bank].begin());
    }
    auto newMbc = gbMbcFactory.create(std::move(romBanks), std::move(ramBanks), type);

    gbcCartridge = isGbc;
    header = std::move(parsedHeader);
    mbc = std::move(newMbc);
}

bool GbCartridge::isGbcCartridge() const
{
    return gbcCartridge;
}

GbCartridgeHeader GbCartridge::cartridgeHeader() const
{
    return header;
}

bool GbCartridge::hasBattery() const
{
    return mbc && mbc->hasBattery();
}

std::size_t GbCartridge::ramSize() const
{
    return mbc ? mbc->ramSize() : 0;
}

std::vector<uint8_t> GbCartridge::dumpRam() const
{
    return mbc ? mbc->dumpRam() : std::vector<uint8_t> {};
}

void GbCartridge::loadRam(const std::vector<uint8_t>& data)
{
    if (mbc) {
        mbc->loadRam(data);
    }
}

bool GbCartridge::hasRtc() const
{
    return mbc && mbc->hasRtc();
}

std::vector<uint8_t> GbCartridge::dumpRtc()
{
    return mbc ? mbc->dumpRtc() : std::vector<uint8_t> {};
}

void GbCartridge::loadRtc(const std::vector<uint8_t>& data)
{
    if (mbc) {
        mbc->loadRtc(data);
    }
}

void GbCartridge::advanceRtc(uint64_t seconds)
{
    if (mbc) {
        mbc->advanceRtc(seconds);
    }
}

std::size_t GbCartridge::findHeaderOffset(const std::vector<uint8_t>& buffer)
{
    if (buffer.size() < 0x8000) {
        return 0;
    }
    const std::size_t footerOffset = buffer.size() - 0x8000;
    if (footerOffset + 0x150 > buffer.size()) {
        return 0;
    }
    if (!isMmm01Header(buffer.data() + footerOffset)) {
        return 0;
    }
    return footerOffset;
}

GbCartridgeHeader GbCartridge::parseHeader(const uint8_t* headerBytes)
{
    GbCartridgeHeader header;
    header.cgb = (headerBytes[0x143] & 0x80) != 0;
    header.cgbOnly = headerBytes[0x143] == 0xC0;
    header.type = headerBytes[0x147];
    if (header.type == 0x11 && isManiMmm01Header(headerBytes, header.type)) {
        header.type = 0x0B;
    }
    header.publisher = getPublisherFromHeader(headerBytes);
    header.region = headerBytes[0x14A] == 0 ? "Japan" : "World";
    std::copy_n(headerBytes + 0x134, 16, header.titleBytes.begin());
    header.oldLicensee = headerBytes[0x14B];
    header.newLicensee = {headerBytes[0x144], headerBytes[0x145]};

    for (std::size_t i = 0x134; i <= 0x142; ++i) {
        const char character = static_cast<char>(headerBytes[i]);
        if (character == '\0') {
            break;
        }
        header.title.push_back(character >= 0x20 && character < 0x7F ? character : '.');
    }
    while (!header.title.empty()
        && (header.title.back() == ' ' || header.title.back() == '.')) {
        header.title.pop_back();
    }
    if (header.title.empty()) {
        header.title = "Unknown";
    }
    return header;
}

GbCartridgeHeader GbCartridge::readHeader(const std::string& filePath)
{
    std::ifstream input(filePath, std::ios::in | std::ios::binary);
    if (!input.is_open()) {
        throw std::runtime_error("Load cartridge file failed!");
    }

    std::array<uint8_t, 0x150> headerBytes {};
    input.read(reinterpret_cast<char*>(headerBytes.data()),
        static_cast<std::streamsize>(headerBytes.size()));
    if (input.gcount() != static_cast<std::streamsize>(headerBytes.size())) {
        throw std::runtime_error("Cartridge file is not correct!");
    }

    input.seekg(0, std::ios::end);
    const std::streamoff fileSize = input.tellg();
    if (fileSize >= 0x8000) {
        std::array<uint8_t, 0x150> footerBytes {};
        input.seekg(static_cast<std::streamoff>(fileSize - 0x8000), std::ios::beg);
        input.read(reinterpret_cast<char*>(footerBytes.data()),
            static_cast<std::streamsize>(footerBytes.size()));
        if (input.gcount() == static_cast<std::streamsize>(footerBytes.size())
            && isMmm01Header(footerBytes.data())) {
            headerBytes = footerBytes;
        }
    }

    return parseHeader(headerBytes.data());
}

GbCartridgeHeader GbCartridge::readHeader(const std::vector<uint8_t>& buffer)
{
    if (buffer.size() < 0x150) {
        throw std::runtime_error("Cartridge file is not correct!");
    }
    const std::size_t headerOffset = findHeaderOffset(buffer);
    if (headerOffset + 0x150 > buffer.size()) {
        throw std::runtime_error("Cartridge file is not correct!");
    }
    return parseHeader(buffer.data() + headerOffset);
}

std::string GbCartridge::getPublisherFromHeader(const uint8_t* headerBytes)
{
    std::string cartridgePublisher;
    if (headerBytes[0x14B] == 0x33) {
        char newLicenseCode[3] = {
            static_cast<char>(headerBytes[0x144]),
            static_cast<char>(headerBytes[0x145]),
            0,
        };
        if (newLicenseCodeMap.contains(std::string(newLicenseCode))) {
            cartridgePublisher = newLicenseCodeMap.at(std::string(newLicenseCode));
        }
        else {
            cartridgePublisher = "Unknown";
        }
    }
    else {
        const uint8_t licenseCode = headerBytes[0x14B];
        if (licenseCodeMap.contains(licenseCode)) {
            cartridgePublisher = licenseCodeMap.at(licenseCode);
        }
        else {
            cartridgePublisher = "Unknown";
        }
    }
    return cartridgePublisher;
}

size_t GbCartridge::getRamSizeFromCartridge(uint8_t flag)
{
    if (flag == 0) {
        return 0;
    }
    if (flag <= 4) {
        return 0x200 << (flag * 2);
    }
    if (flag == 5) {
        return 0x1'0000;
    }
    throw std::runtime_error("Cartridge file is not correct!");
}

size_t GbCartridge::getRomSizeFromCartridge(uint8_t flag)
{
    if (flag <= 8) {
        return (RomBankSize * 2) << flag;
    }
    if (flag >= 0x52 && flag <= 0x54) {
        return 0x10'0000 + (0x2'0000 << (flag - 0x52));
    }
    throw std::runtime_error("Cartridge file is not correct!");
}

bool GbCartridge::validate(const std::vector<uint8_t>& buffer, const std::size_t headerOffset,
    const std::size_t romSize, const bool gbcCartridge) const
{
    for (size_t i = 0x104; i < 0x134; i++) {
        if (buffer.at(headerOffset + i) != nintendoLogoData[i - 0x104]) {
            return false;
        }
    }

    const bool isMmm01 = headerOffset != 0 && isMmm01Header(buffer.data() + headerOffset);
    if (isMmm01) {
        // MMM01 headers sit in the menu bank at the end of the ROM.  Some
        // dumps leave the header ROM-size field describing the menu rather
        // than the whole cartridge, so validate the actual file layout.
        if (romSize < 0x8000 || romSize > 0x80'0000 || (romSize & (romSize - 1)) != 0) {
            return false;
        }
    } else if (getRomSizeFromCartridge(buffer.at(headerOffset + 0x148)) != romSize) {
        return false;
    }

    uint8_t headerCheckSum = 0;
    for (size_t i = 0x134; i <= 0x014C; i++) {
        headerCheckSum = headerCheckSum - buffer.at(headerOffset + i) - 1;
    }
    if (buffer.at(headerOffset + 0x14D) != headerCheckSum) {
        return false;
    }

    if (gbcCartridge) {
        const std::size_t checksumOffset = headerOffset + 0x14E;
        uint16_t checkSum = std::accumulate(buffer.begin(), buffer.end(), 0);
        checkSum = checkSum - buffer.at(checksumOffset) - buffer.at(checksumOffset + 1);
        if (checkSum != ((buffer.at(checksumOffset) << 8) | buffer.at(checksumOffset + 1))) {
            return false;
        }
    }

    return true;
}

}  // namespace qnemu