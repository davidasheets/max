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

enum class SmartFileFormat : uint16_t {
    UNSPECIFIED = 0,
    V70 = 70,
    V71 = 71,
    /* V71 with 8 teams: per-team arrays of PLAYER_TEAM_MAX entries, aliens as team 8, 32 bit cargo map */
    V72 = 72,
    /* V72 with Small Mining Station (SMLMINE, 94 unit types in per-team unit arrays) */
    V73 = 73,
    /* V73 with the Enemy halt switch of each team in its team record instead of one value in the options (merge of
     * klei1984/max 2026-12, which made that change in V71)
     */
    V74 = 74,
    LATEST = 74,
    UNSUPPORTED = 0xFFFF,
};

/* The layouts of the klei1984/max merge (2026-12): spotted unit records with their snapshot (SpottedUnit::FileLoad),
 * ground and air paths with their halt square (GroundPath::FileLoad, AirPath::FileLoad) and the enemy halt switch in
 * the team records. klei1984/max gave them the format number V71 without a new number; in this fork V71, V72 and V73
 * saves were written before the merge with the earlier layouts, so only V74 and later have them (a V71 save of a
 * klei1984/max build since 2026-12 is read as one of the earlier layout and is not loaded).
 */
[[nodiscard]] constexpr bool SmartFile_HasMergeLayout(SmartFileFormat format) { return format >= SmartFileFormat::V74; }

/* Marks the checksum trailer at the end of a save file: the bytes "MXCK" followed by the CRC-32 (uint32) of every
 * byte before the marker. Readers that do not know the trailer stop reading before it.
 */
constexpr uint32_t SmartFile_ChecksumMagic{0x4B43584DuL};

/* What SmartFileReader::Open() found at the end of a V71/V72 file: no trailer (older versions, or the trailer is cut
 * off), a trailer that matches the content, or one that does not.
 */
enum class SmartFileChecksum : uint8_t { NONE, OK, BAD };

class SmartFileReader {
    uint16_t m_format;
    bool m_failed{false};
    uint64_t m_position{0};
    uint64_t m_data_end{0};
    SmartFileChecksum m_checksum{SmartFileChecksum::NONE};

    void CheckTrailer() noexcept;
    void LoadObject(FileObject& object) noexcept;
    [[nodiscard]] uint32_t ReadIndex() noexcept;
    void SetFormat(const uint16_t format) noexcept;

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
    [[nodiscard]] bool SetFormat(const uint16_t format) noexcept;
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
