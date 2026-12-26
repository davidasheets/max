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

#include "smartfile.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

#include "atomicfile.hpp"
#include "crc32.hpp"
#include "registerarray.hpp"

SmartFileReader::SmartFileReader() noexcept : m_format(static_cast<uint16_t>(SmartFileFormat::UNSPECIFIED)) {};

SmartFileReader::SmartFileReader(const std::string& path) noexcept
    : m_format(static_cast<uint16_t>(SmartFileFormat::UNSPECIFIED)) {
    Open(path);
}

SmartFileReader::~SmartFileReader() noexcept { Close(); }

/* TO BE DELETED with OLD_V71 to OLD_V74: tells the saves of this version with the numbers 71 to 74 from those of
 * klei1984/max. The block is the last thing in the file: its magic number, its version and a text up to the end.
 */
bool SmartFileReader::HasExtensionsBlock() noexcept {
    constexpr uint64_t block_header{3 * sizeof(uint32_t)};

    if (m_data_end < block_header) {
        return false;
    }

    std::vector<uint8_t> content(m_data_end);

    if (fseek(file, 0, SEEK_SET) != 0 || fread(content.data(), content.size(), 1, file) != 1) {
        return false;
    }

    for (uint64_t offset = m_data_end - block_header + 1; offset-- > 0;) {
        uint32_t block[3];

        memcpy(block, &content[offset], sizeof(block));

        if (block[0] == SmartFile_ExtensionsMagic && block[1] == SmartFile_ExtensionsVersion &&
            offset + block_header + block[2] == m_data_end) {
            return true;
        }
    }

    return false;
}

SmartFileFormat SmartFileReader::FindFormat() noexcept {
    uint16_t number;

    fseek(file, 0, SEEK_SET);

    if (fread(&number, sizeof(number), 1, file) != 1) {
        return SmartFileFormat::UNSUPPORTED;
    }

    if (number == static_cast<uint16_t>(SmartFileFormat::V70)) {
        return SmartFileFormat::V70;
    }

    if (number == SmartFile_OwnNumber) {
        uint32_t header[4];

        CheckTrailer();

        /* a file that is cut never ends with a matching checksum */
        if (m_checksum == SmartFileChecksum::NONE) {
            m_checksum = SmartFileChecksum::BAD;
        }

        if (fseek(file, 0, SEEK_SET) != 0 || fread(header, sizeof(header), 1, file) != 1 ||
            header[0] != SmartFile_OwnNumber || header[1] < SmartFile_OldestOwnRevision ||
            header[1] > SmartFile_OwnRevision) {
            return SmartFileFormat::UNSUPPORTED;
        }

        m_has_order_stack = header[1] >= 2;

        if (memcmp(&header[2], SmartFile_KleiTableSizes, sizeof(SmartFile_KleiTableSizes)) == 0) {
            return SmartFileFormat::OWN;
        }

        if (memcmp(&header[2], SmartFile_OwnTableSizes, sizeof(SmartFile_OwnTableSizes)) == 0) {
            return SmartFileFormat::OWN_LARGE;
        }

        return SmartFileFormat::UNSUPPORTED;
    }

    if (number >= 71 && number <= 74) {
        CheckTrailer();

        if (HasExtensionsBlock()) {
            constexpr uint16_t offset = static_cast<uint16_t>(SmartFileFormat::OLD_V71) - 71;

            return static_cast<SmartFileFormat>(number + offset);
        }
    }

    m_has_order_stack = number == SmartFile_KleiNumber;

    return number == SmartFile_KleiNumber ? SmartFileFormat::V71 : SmartFileFormat::UNSUPPORTED;
}

bool SmartFileReader::Open(const std::string& path) noexcept {
    Close();

    m_failed = false;
    m_has_order_stack = false;
    m_position = 0;
    m_data_end = 0;
    m_checksum = SmartFileChecksum::NONE;

    file = fopen(path.c_str(), "rb");

    if (file) {
        if (fseek(file, 0, SEEK_END) == 0) {
            const long size = ftell(file);

            m_data_end = size > 0 ? static_cast<uint64_t>(size) : 0;
        }

        m_format = static_cast<uint16_t>(FindFormat());

        fseek(file, 0, SEEK_SET);
    }

    return file != nullptr;
}

/* The saves of this version end with "MXCK" and the CRC-32 of everything before it. The
 * trailer is not part of the data: m_data_end stops before it, whether it matches or not.
 */
void SmartFileReader::CheckTrailer() noexcept {
    constexpr uint64_t trailer_size{2 * sizeof(uint32_t)};

    if (m_data_end < trailer_size) {
        return;
    }

    uint32_t trailer[2];

    if (fseek(file, static_cast<long>(m_data_end - trailer_size), SEEK_SET) != 0 ||
        fread(trailer, sizeof(trailer), 1, file) != 1 || trailer[0] != SmartFile_ChecksumMagic) {
        return;
    }

    const uint64_t data_size = m_data_end - trailer_size;
    uint8_t buffer[16384];
    uint64_t offset{0};
    uint32_t crc = Crc32_Init();

    fseek(file, 0, SEEK_SET);

    while (offset < data_size) {
        const size_t chunk = static_cast<size_t>(std::min<uint64_t>(sizeof(buffer), data_size - offset));

        if (fread(buffer, chunk, 1, file) != 1) {
            break;
        }

        crc = Crc32_Update(crc, buffer, chunk);
        offset += chunk;
    }

    m_data_end = data_size;
    m_checksum =
        (offset == data_size && Crc32_Final(crc) == trailer[1]) ? SmartFileChecksum::OK : SmartFileChecksum::BAD;

    if (m_checksum == SmartFileChecksum::BAD) {
        SDL_Log("Error: the checksum of the save file does not match, the file is damaged.");
    }
}

bool SmartFileReader::HasOrderStack() const noexcept { return m_has_order_stack; }

bool SmartFileReader::Close() noexcept {
    bool result{false};

    read_objects.Release();

    if (file != nullptr) {
        result = fclose(file) != EOF;
        file = nullptr;
    }

    return result;
}

bool SmartFileReader::Read(void* const buffer, const size_t size) noexcept {
    if (size == 0) {
        return true;
    }

    if (file == nullptr || m_failed || size > GetRemaining() || fread(buffer, size, 1, file) != 1) {
        /* a cut or damaged file: the reader remembers it, the value is zero rather than left over memory */
        memset(buffer, 0, size);
        m_failed = true;

        return false;
    }

    m_position += size;

    return true;
}

bool SmartFileReader::HasFailed() const noexcept { return m_failed; }

void SmartFileReader::SetFailed() noexcept { m_failed = true; }

uint64_t SmartFileReader::GetRemaining() const noexcept {
    return m_data_end > m_position ? m_data_end - m_position : 0;
}

SmartFileChecksum SmartFileReader::GetChecksum() const noexcept { return m_checksum; }

void SmartFileReader::LoadObject(FileObject& object) noexcept {
    read_objects.Insert(&object);

    object.FileLoad(*this);
}

[[nodiscard]] uint32_t SmartFileReader::ReadIndex() noexcept {
    uint32_t value{0uL};

    if (m_format == static_cast<uint16_t>(SmartFileFormat::V70)) {
        uint16_t index;

        if (!Read(index)) {
            index = 0uL;
        }

        value = index;

    } else {
        uint32_t index;

        if (!Read(index)) {
            index = 0uL;
        }

        value = index;
    }

    return value;
}

[[nodiscard]] uint32_t SmartFileReader::ReadObjectCount() noexcept {
    uint32_t value{0uL};

    if (m_format == static_cast<uint16_t>(SmartFileFormat::V70)) {
        uint16_t count;

        if (!Read(count)) {
            count = 0uL;
        }

        value = count;

    } else {
        uint32_t count;

        if (!Read(count)) {
            count = 0uL;
        }

        value = count;
    }

    /* every object takes at least one byte, a larger count is damage */
    if (value > GetRemaining()) {
        m_failed = true;
        value = 0uL;
    }

    return value;
}

[[nodiscard]] FileObject* SmartFileReader::ReadObject() noexcept {
    const uint32_t object_index = ReadIndex();
    FileObject* object{nullptr};

    if (object_index != 0uL) {
        if (read_objects.GetCount() >= object_index) {
            object = &read_objects[object_index - 1];

        } else {
            const uint32_t type_index = ReadIndex();

            /* a new object always takes the next index, anything else is a damaged file */
            if (m_failed || object_index != read_objects.GetCount() + 1 || type_index == 0uL ||
                type_index > RegisterClass::GetRegister().GetCount()) {
                m_failed = true;

                return nullptr;
            }

            object = RegisterClass::GetRegister()[type_index - 1].Allocate();

            if (object == nullptr) {
                m_failed = true;

                return nullptr;
            }

            LoadObject(*object);
        }
    }

    return object;
}

SmartFileWriter::SmartFileWriter() noexcept
    : m_format(static_cast<uint16_t>(SmartFileFormat::OWN_LARGE)), m_crc(Crc32_Init()){};

SmartFileWriter::SmartFileWriter(const std::string& path) noexcept
    : m_format(static_cast<uint16_t>(SmartFileFormat::OWN_LARGE)), m_crc(Crc32_Init()) {
    Open(path);
}

/* A file that was neither committed nor closed is abandoned, the target keeps its previous content. */
SmartFileWriter::~SmartFileWriter() noexcept { Abandon(); }

void SmartFileWriter::ResetObjects() noexcept {
    for (auto it = objects.Begin(), it_end = objects.End(); it != it_end; ++it) {
        (*it).SetIndex(0);
    }

    objects.Clear();
}

void SmartFileWriter::Abandon() noexcept {
    ResetObjects();

    if (file != nullptr) {
        fclose(file);
        file = nullptr;
    }

    if (!filepath.empty()) {
        std::error_code ec;

        std::filesystem::remove(filepath, ec);

        if (ec) {
            SDL_Log("%s", ec.message().c_str());
        }

        filepath.clear();
    }

    target_path.clear();
}

bool SmartFileWriter::Open(const std::string& path) noexcept {
    Abandon();

    m_failed = false;
    m_trailer_written = false;
    m_crc = Crc32_Init();

    target_path = std::filesystem::path(path).lexically_normal();
    filepath = AtomicFile_TempPath(target_path);

    file = fopen(filepath.string().c_str(), "wb");

    if (file == nullptr) {
        SDL_Log("Error: cannot open %s for writing.", filepath.string().c_str());

        m_failed = true;
    }

    return file != nullptr;
}

bool SmartFileWriter::VerifyChecksumTrailer() const noexcept {
    bool result{false};
    FILE* const check = fopen(filepath.string().c_str(), "rb");

    if (check != nullptr) {
        uint8_t buffer[4096];
        uint8_t tail[8];
        uint32_t crc = Crc32_Init();
        size_t tail_size{0};
        bool read_error{false};

        /* the last 8 bytes are held back from the CRC */
        for (;;) {
            const size_t count = fread(buffer, 1, sizeof(buffer), check);

            if (count > 0) {
                uint8_t joined[sizeof(buffer) + sizeof(tail)];

                memcpy(joined, tail, tail_size);
                memcpy(joined + tail_size, buffer, count);

                const size_t total = tail_size + count;

                if (total > sizeof(tail)) {
                    crc = Crc32_Update(crc, joined, total - sizeof(tail));
                    tail_size = sizeof(tail);

                } else {
                    tail_size = total;
                }

                memcpy(tail, joined + total - tail_size, tail_size);
            }

            if (count < sizeof(buffer)) {
                read_error = ferror(check) != 0;

                break;
            }
        }

        fclose(check);

        if (!read_error && tail_size == sizeof(tail)) {
            uint32_t magic;
            uint32_t stored;

            memcpy(&magic, tail, sizeof(magic));
            memcpy(&stored, tail + sizeof(magic), sizeof(stored));

            result = magic == SmartFile_ChecksumMagic && stored == Crc32_Final(crc);
        }
    }

    return result;
}

bool SmartFileWriter::Commit() noexcept {
    bool result{false};

    ResetObjects();

    if (file != nullptr) {
        if (!AtomicFile_Sync(file)) {
            m_failed = true;
        }

        if (fclose(file) == EOF) {
            m_failed = true;
        }

        file = nullptr;

        if (!m_failed && m_trailer_written && !VerifyChecksumTrailer()) {
            SDL_Log("Error: checksum verification of %s failed.", filepath.string().c_str());

            m_failed = true;
        }

        if (!m_failed) {
            std::string error;

            if (AtomicFile_Replace(filepath, target_path, error)) {
                result = true;
                filepath.clear();

            } else {
                SDL_Log("Error: %s.", error.c_str());

                m_failed = true;
            }
        }
    }

    if (!result) {
        if (target_path.empty() == false) {
            SDL_Log("Error: writing %s failed, the previous file is kept.", target_path.string().c_str());
        }

        Abandon();
    }

    target_path.clear();

    return result;
}

bool SmartFileWriter::Close() noexcept { return Commit(); }

void SmartFileWriter::Delete() noexcept { Abandon(); }

bool SmartFileWriter::Write(const void* const buffer, const size_t size) noexcept {
    if (file == nullptr) {
        m_failed = true;

        return false;
    }

    if (size > 0 && fwrite(buffer, size, 1, file) != 1) {
        m_failed = true;

        return false;
    }

    m_crc = Crc32_Update(m_crc, buffer, size);

    return true;
}

bool SmartFileWriter::HasFailed() const noexcept { return m_failed; }

uint32_t SmartFileWriter::GetChecksum() const noexcept { return Crc32_Final(m_crc); }

bool SmartFileWriter::WriteChecksumTrailer() noexcept {
    const uint32_t magic = SmartFile_ChecksumMagic;
    const uint32_t checksum = GetChecksum();

    if (file == nullptr || fwrite(&magic, sizeof(magic), 1, file) != 1 ||
        fwrite(&checksum, sizeof(checksum), 1, file) != 1) {
        m_failed = true;

        return false;
    }

    m_trailer_written = true;

    return true;
}

void SmartFileWriter::AddObject(FileObject* const object) noexcept {
    objects.PushBack(*object);
    object->SetIndex(objects.GetCount());
}

void SmartFileWriter::SaveObject(FileObject* const object) noexcept {
    AddObject(object);
    object->FileSave(*this);
}

void SmartFileWriter::WriteIndex(const uint32_t index) noexcept { Write(index); }

void SmartFileWriter::WriteObjectCount(const uint32_t count) noexcept { Write(count); }

void SmartFileWriter::WriteObject(FileObject* const object) noexcept {
    if (nullptr == object) {
        WriteIndex(0);

    } else {
        const uint32_t object_index = object->GetIndex();

        if (object_index != 0uL) {
            Write(object_index);

        } else {
            WriteIndex(objects.GetCount() + 1);
            WriteIndex(object->GetTypeIndex());
            SaveObject(object);
        }
    }
}

SmartFileFormat SmartFileReader::GetFormat() noexcept { return static_cast<SmartFileFormat>(m_format); }

SmartFileFormat SmartFileWriter::GetFormat() noexcept { return static_cast<SmartFileFormat>(m_format); }

void SmartFileReader::ReadHeader() noexcept {
    uint32_t header[4];

    Read(header, (SmartFile_IsOwn(GetFormat()) ? 4 : 1) * sizeof(uint32_t));
}

void SmartFileWriter::SetFormat(const SmartFileFormat format) noexcept {
    SDL_assert(SmartFile_IsOwn(format));

    m_format = static_cast<uint16_t>(format);
}

bool SmartFileWriter::WriteHeader() noexcept {
    const auto& table_sizes =
        GetFormat() == SmartFileFormat::OWN ? SmartFile_KleiTableSizes : SmartFile_OwnTableSizes;
    const uint32_t header[4]{SmartFile_OwnNumber, SmartFile_OwnRevision, table_sizes[0], table_sizes[1]};

    return Write(header, sizeof(header));
}
