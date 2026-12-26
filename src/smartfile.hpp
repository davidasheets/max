/* Copyright (c) 2021 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef SMARTFILE_HPP
#define SMARTFILE_HPP

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "fileobject.hpp"
#include "smartarray.hpp"
#include "smartlist.hpp"

/* The first number of a save file.
 *
 * 70, 71 and up belong to klei1984/max. Saves of this version start with SmartFile_OwnNumberBase + the number of the
 * klei1984/max layout they are built on, so the two can never be mistaken for each other: 1071 is the V71 layout of
 * klei1984/max followed by the extensions block (see SaveLoad_ExtensionsMagic). When a merge brings a new number, raise
 * SmartFile_KleiNumber with it.
 *
 * Three more numbers follow in a save of this version: SmartFile_OwnRevision, to be raised whenever the layout changes
 * while the number of klei1984/max stays, and the sizes of the tables per team and per unit type. Games of the teams 1
 * to 4 without Small Mining Stations have the sizes of klei1984/max, all others the sizes of this version.
 */
constexpr uint16_t SmartFile_KleiNumber{71};
constexpr uint16_t SmartFile_OwnNumberBase{1000};
constexpr uint16_t SmartFile_OwnNumber{SmartFile_OwnNumberBase + SmartFile_KleiNumber};
/* 1: saves until 2026-12-26, one waiting order per unit; 2: the order stack and the status bits of klei1984/max */
constexpr uint32_t SmartFile_OwnRevision{2};
constexpr uint32_t SmartFile_OldestOwnRevision{1};
/* teams with the aliens, unit types */
constexpr uint32_t SmartFile_KleiTableSizes[2]{5, 93};
constexpr uint32_t SmartFile_OwnTableSizes[2]{9, 94};

/* The layout of a save file as SmartFileReader::Open() finds it. The values are not the numbers in the file. */
enum class SmartFileFormat : uint16_t {
    UNSPECIFIED = 0,
    /* the original game and the released versions of klei1984/max */
    V70 = 70,
    /* klei1984/max with the layout of the last merge. Its development versions changed the layout more than once without
     * a new number, the earlier ones are refused (see SaveLoad_GetSaveFileInfo)
     */
    V71 = 71,

    /* TO BE DELETED in the future, with everything that names them: saves of this version from before the number 1071.
     * Files with the numbers 71 to 74 that have the extensions block, files of klei1984/max never have it.
     */
    OLD_V71 = 171,
    /* 8 teams: per-team arrays of PLAYER_TEAM_MAX entries, aliens as team 8, 32 bit cargo map */
    OLD_V72 = 172,
    /* Small Mining Station (SMLMINE, 94 unit types in per-team unit arrays) */
    OLD_V73 = 173,
    /* the layout of the klei1984/max merge of 2026-12 */
    OLD_V74 = 174,

    /* SmartFile_OwnNumber with SmartFile_KleiTableSizes */
    OWN = 1000,
    /* SmartFile_OwnNumber with SmartFile_OwnTableSizes */
    OWN_LARGE = 1001,

    UNSUPPORTED = 0xFFFF,
};

[[nodiscard]] constexpr bool SmartFile_IsOwn(SmartFileFormat format) {
    return format == SmartFileFormat::OWN || format == SmartFileFormat::OWN_LARGE;
}

/* TO BE DELETED with OLD_V71 to OLD_V74: saves from before the klei1984/max merge of 2026-12. It brought the snapshots
 * of the spotted unit records, the halt square of ground and air paths and the enemy halt switch of each team.
 */
[[nodiscard]] constexpr bool SmartFile_IsBeforeMerge(SmartFileFormat format) {
    return format == SmartFileFormat::OLD_V71 || format == SmartFileFormat::OLD_V72 ||
           format == SmartFileFormat::OLD_V73;
}

[[nodiscard]] constexpr bool SmartFile_HasMergeLayout(SmartFileFormat format) {
    return format != SmartFileFormat::V70 && !SmartFile_IsBeforeMerge(format);
}

/* The extensions block at the end of the saves of this version: the bytes "MXPE", a version and a JSON text. */
constexpr uint32_t SmartFile_ExtensionsMagic{0x4550584DuL};
constexpr uint32_t SmartFile_ExtensionsVersion{1};

/* Marks the checksum trailer at the end of a save file: the bytes "MXCK" followed by the CRC-32 (uint32) of every
 * byte before the marker. Readers that do not know the trailer stop reading before it.
 */
constexpr uint32_t SmartFile_ChecksumMagic{0x4B43584DuL};

/* What SmartFileReader::Open() found at the end of a save file: no trailer (older versions, or the trailer is cut
 * off), a trailer that matches the content, or one that does not.
 */
enum class SmartFileChecksum : uint8_t { NONE, OK, BAD };

class SmartFileReader {
    uint16_t m_format;
    bool m_failed{false};
    bool m_has_order_stack{false};
    uint64_t m_position{0};
    uint64_t m_data_end{0};
    SmartFileChecksum m_checksum{SmartFileChecksum::NONE};

    void CheckTrailer() noexcept;
    void LoadObject(FileObject& object) noexcept;
    [[nodiscard]] uint32_t ReadIndex() noexcept;
    [[nodiscard]] SmartFileFormat FindFormat() noexcept;
    [[nodiscard]] bool HasExtensionsBlock() noexcept;

protected:
    FILE* file{nullptr};
    SmartArray<FileObject> read_objects;

public:
    SmartFileReader() noexcept;
    explicit SmartFileReader(const std::string& path) noexcept;
    ~SmartFileReader() noexcept;

    bool Open(const std::string& path) noexcept;
    bool Close() noexcept;
    bool Read(void* buffer, size_t size) noexcept;
    template <typename T>
    bool Read(T& buffer) noexcept;
    bool Read(std::string& text) noexcept;
    bool Read(std::vector<uint8_t>& buffer) noexcept;
    [[nodiscard]] uint32_t ReadObjectCount() noexcept;
    [[nodiscard]] FileObject* ReadObject() noexcept;
    [[nodiscard]] SmartFileFormat GetFormat() noexcept;
    /// \return true when the units of the save have the order stack and the status bits of the klei1984/max merge of
    /// 2026-12-26. Earlier saves have one waiting order per unit and are converted.
    [[nodiscard]] bool HasOrderStack() const noexcept;
    /// Reads the numbers at the start of a save that is not V70, GetFormat() tells what they mean.
    void ReadHeader() noexcept;
    /// \return true once any read went past the data, failed, or met an invalid object reference (sticky). Failed
    /// reads fill their buffer with zeros.
    [[nodiscard]] bool HasFailed() const noexcept;
    /// Marks the file as damaged, for checks done by the objects that read it.
    void SetFailed() noexcept;
    /// \return The number of bytes left before the end of the data (the checksum trailer is not data).
    [[nodiscard]] uint64_t GetRemaining() const noexcept;
    [[nodiscard]] SmartFileChecksum GetChecksum() const noexcept;
};

class SmartFileWriter {
    std::filesystem::path filepath;
    std::filesystem::path target_path;
    uint16_t m_format;
    bool m_failed{false};
    bool m_trailer_written{false};
    uint32_t m_crc;

    void SaveObject(FileObject* object) noexcept;
    void WriteIndex(const uint32_t index) noexcept;
    void ResetObjects() noexcept;
    void Abandon() noexcept;
    [[nodiscard]] bool VerifyChecksumTrailer() const noexcept;

protected:
    FILE* file{nullptr};
    SmartList<FileObject> objects;

    void AddObject(FileObject* object) noexcept;

public:
    SmartFileWriter() noexcept;
    explicit SmartFileWriter(const std::string& path) noexcept;
    ~SmartFileWriter() noexcept;

    /// Opens the temporary file next to \p path, the file at \p path is only replaced by Commit().
    bool Open(const std::string& path) noexcept;
    /// Same as Commit().
    bool Close() noexcept;
    /// Finishes the file and replaces the target with it. On any failure the target is left untouched.
    bool Commit() noexcept;
    /// Abandons the file: removes the temporary file, the target is never touched.
    void Delete() noexcept;
    bool Write(const void* buffer, size_t size) noexcept;
    template <typename T>
    bool Write(const T& buffer) noexcept;
    bool Write(const std::string& string) noexcept;
    bool Write(const std::vector<uint8_t>& buffer) noexcept;
    void WriteObjectCount(const uint32_t count) noexcept;
    void WriteObject(FileObject* object) noexcept;
    [[nodiscard]] SmartFileFormat GetFormat() noexcept;
    /// Chooses the layout of the save: OWN or OWN_LARGE.
    void SetFormat(const SmartFileFormat format) noexcept;
    /// Writes the numbers at the start of the save for the chosen layout.
    bool WriteHeader() noexcept;
    /// \return true if opening or any write failed (sticky).
    [[nodiscard]] bool HasFailed() const noexcept;
    /// \return The CRC-32 of every byte written so far, not counting a checksum trailer.
    [[nodiscard]] uint32_t GetChecksum() const noexcept;
    /// Appends SmartFile_ChecksumMagic and the checksum of everything written before it.
    bool WriteChecksumTrailer() noexcept;
};

template <typename T>
inline bool SmartFileReader::Read(T& buffer) noexcept {
    return Read(&buffer, sizeof(T));
}

template <typename T>
inline bool SmartFileWriter::Write(const T& buffer) noexcept {
    return Write(&buffer, sizeof(T));
}

inline bool SmartFileReader::Read(std::string& text) noexcept {
    uint32_t length;
    bool result{false};

    if (Read(length)) {
        if (length > GetRemaining()) {
            /* a damaged length, nothing is allocated for it */
            SetFailed();
            text = "";

        } else if (length) {
            auto buffer = std::make_unique<char[]>(length);

            if (Read(buffer.get(), length)) {
                text = std::string(buffer.get(), length);
                result = true;

            } else {
                text = "";
            }

        } else {
            text = "";

            result = true;
        }
    }

    return result;
}

inline bool SmartFileWriter::Write(const std::string& text) noexcept {
    uint32_t length = static_cast<uint32_t>(text.length());
    bool result{false};

    if (Write(length)) {
        if (length) {
            if (Write(text.c_str(), length)) {
                result = true;
            }

        } else {
            result = true;
        }
    }

    return result;
}

inline bool SmartFileReader::Read(std::vector<uint8_t>& buffer) noexcept {
    uint32_t length;
    bool result{false};

    if (Read(length)) {
        if (length > GetRemaining()) {
            /* a damaged length, nothing is allocated for it */
            SetFailed();
            buffer.clear();

        } else if (length) {
            buffer.resize(length);

            if (Read(buffer.data(), buffer.size())) {
                result = true;

            } else {
                buffer.clear();
            }

        } else {
            buffer.clear();

            result = true;
        }
    }

    return result;
}

inline bool SmartFileWriter::Write(const std::vector<uint8_t>& buffer) noexcept {
    uint32_t length = static_cast<uint32_t>(buffer.size());
    bool result{false};

    if (Write(length)) {
        if (length) {
            if (Write(buffer.data(), length)) {
                result = true;
            }
        }
    }

    return result;
}

#endif /* SMARTFILE_HPP */
