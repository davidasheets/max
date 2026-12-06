/* Copyright (c) 2023 M.A.X. Port Team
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

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>

#include "crc32.hpp"
#include "fileteams.hpp"
#include "point.hpp"
#include "registerarray.hpp"
#include "resourcetable.hpp"

static uint32_t TestSmartFileObject_TypeIndex{0};

class TestSmartFileObject : public FileObject {
    int8_t int8{0};
    uint8_t uint8{0};
    int16_t int16{0};
    uint16_t uint16{0};
    int32_t int32{0};
    uint32_t uint32a{0};
    uint32_t uint32b{0};
    Point point;

public:
    TestSmartFileObject() noexcept = default;
    ~TestSmartFileObject() noexcept = default;

    static FileObject* Allocate() noexcept;

    [[nodiscard]] uint32_t GetTypeIndex() const override { return TestSmartFileObject_TypeIndex; }
    void FileLoad(SmartFileReader& file) noexcept override {
        file.Read(int8);
        file.Read(uint8);
        file.Read(int16);
        file.Read(uint16);
        file.Read(int32);
        file.Read(uint32a);
        file.Read(uint32b);
        file.Read(point);
    }
    void FileSave(SmartFileWriter& file) noexcept override {
        file.Write(int8);
        file.Write(uint8);
        file.Write(int16);
        file.Write(uint16);
        file.Write(int32);
        file.Write(uint32a);
        file.Write(uint32b);
        file.Write(point);
    }

    int8_t GetInt8() const { return int8; }
    uint8_t GetUint8() const { return uint8; }
    int16_t GetInt16() const { return int16; }
    int32_t GetInt32() const { return int32; }
    uint16_t GetUint16() const { return uint16; }
    uint32_t GetUint32a() const { return uint32a; }
    uint32_t GetUint32b() const { return uint32b; }
    const Point& GetPoint() const { return point; }

    void SetInt8(int8_t _int8) { int8 = _int8; }
    void SetUint8(uint8_t _uint8) { uint8 = _uint8; }
    void SetInt16(int16_t _int16) { int16 = _int16; }
    void SetUint16(uint16_t _uint16) { uint16 = _uint16; }
    void SetInt32(int32_t _int32) { int32 = _int32; }
    void SetUint32a(uint32_t _uint32a) { uint32a = _uint32a; }
    void SetUint32b(uint32_t _uint32b) { uint32b = _uint32b; }
    void SetPoint(const Point& _point) { point = _point; }
};

FileObject* TestSmartFileObject::Allocate() noexcept { return new (std::nothrow) TestSmartFileObject(); }

class SmartFileTest : public ::testing::Test {
protected:
    void SetUp() override {
        file_path = testing::TempDir() + "smartfile.dat";

        Test_ClassRegister = new (std::nothrow)
            RegisterClass("TestSmartFileObject", &TestSmartFileObject_TypeIndex, &TestSmartFileObject::Allocate);
    }

    void TearDown() override {
        Test_ClassRegister->GetRegister().Release();
        TestSmartFileObject_TypeIndex = 0;

        delete Test_ClassRegister;
    }

public:
    std::string file_path;
    RegisterClass* Test_ClassRegister;
};

TEST_F(SmartFileTest, ReadWrite) {
    uint32_t integer{123456};
    /* the count precedes as many objects as it says, a larger one is refused as damage */
    uint32_t count{2};
    SmartPointer<TestSmartFileObject> object = dynamic_cast<TestSmartFileObject*>(TestSmartFileObject::Allocate());

    object->SetInt8(INT8_MIN);
    object->SetUint8(UINT8_MAX);
    object->SetInt16(INT16_MIN);
    object->SetUint16(UINT16_MAX);
    object->SetInt32(INT32_MIN);
    object->SetUint32a(INT32_MAX);
    object->SetUint32b(UINT32_MAX);
    object->SetPoint(Point(-1, -1));

    SmartFileWriter writer;
    EXPECT_EQ(writer.Open(file_path.c_str()), true);
    EXPECT_EQ(writer.Write(integer), true);
    writer.WriteObjectCount(count);
    writer.WriteObject(object.Get());
    writer.WriteObject(object.Get());
    EXPECT_EQ(writer.Close(), true);

    integer = 0;
    count = 0;

    SmartFileReader reader;
    EXPECT_EQ(reader.Open(file_path.c_str()), true);
    EXPECT_EQ(reader.Read(integer), true);
    count = reader.ReadObjectCount();
    SmartPointer<TestSmartFileObject> object_readback = dynamic_cast<TestSmartFileObject*>(reader.ReadObject());
    SmartPointer<TestSmartFileObject> object_readback_copy = dynamic_cast<TestSmartFileObject*>(reader.ReadObject());
    EXPECT_EQ(reader.Close(), true);

    EXPECT_EQ(integer, 123456);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(object_readback->GetInt8(), INT8_MIN);
    EXPECT_EQ(object_readback->GetUint8(), UINT8_MAX);
    EXPECT_EQ(object_readback->GetInt16(), INT16_MIN);
    EXPECT_EQ(object_readback->GetUint16(), UINT16_MAX);
    EXPECT_EQ(object_readback->GetInt32(), INT32_MIN);
    EXPECT_EQ(object_readback->GetUint32a(), INT32_MAX);
    EXPECT_EQ(object_readback->GetUint32b(), UINT32_MAX);
    EXPECT_EQ(object_readback->GetPoint(), Point(-1, -1));

    EXPECT_EQ(object_readback == object_readback_copy, true);
}

static std::string SmartFileTest_ReadAll(const std::string& path) {
    std::ifstream fs(path, std::ios::binary);

    return std::string((std::istreambuf_iterator<char>(fs)), std::istreambuf_iterator<char>());
}

TEST_F(SmartFileTest, CloseCommitsAndRemovesTemp) {
    const uint32_t value{0x01020304};
    const std::string temp_path = file_path + ".tmp";

    SmartFileWriter writer;
    EXPECT_TRUE(writer.Open(file_path));
    EXPECT_TRUE(std::filesystem::exists(temp_path));
    EXPECT_TRUE(writer.Write(value));
    EXPECT_FALSE(writer.HasFailed());
    EXPECT_TRUE(writer.Close());

    EXPECT_FALSE(std::filesystem::exists(temp_path));
    EXPECT_EQ(SmartFileTest_ReadAll(file_path), std::string(reinterpret_cast<const char*>(&value), sizeof(value)));
}

TEST_F(SmartFileTest, DestroyedWithoutCloseKeepsTarget) {
    const std::string temp_path = file_path + ".tmp";

    {
        std::ofstream fs(file_path, std::ios::binary);

        fs << "previous";
    }

    {
        SmartFileWriter writer;
        const uint32_t value{42};

        EXPECT_TRUE(writer.Open(file_path));
        EXPECT_TRUE(writer.Write(value));
    }

    EXPECT_EQ(SmartFileTest_ReadAll(file_path), "previous");
    EXPECT_FALSE(std::filesystem::exists(temp_path));
}

TEST_F(SmartFileTest, ChecksumTrailer) {
    const std::string temp_path = file_path + ".tmp";
    const std::string text{"some save content"};

    SmartFileWriter writer;
    EXPECT_TRUE(writer.Open(file_path));
    EXPECT_TRUE(writer.Write(text));
    EXPECT_TRUE(writer.Write(uint32_t{7}));
    EXPECT_TRUE(writer.WriteChecksumTrailer());
    EXPECT_TRUE(writer.Commit());
    EXPECT_FALSE(std::filesystem::exists(temp_path));

    const std::string content = SmartFileTest_ReadAll(file_path);

    ASSERT_GT(content.size(), 8u);

    const std::string body = content.substr(0, content.size() - 8);
    const uint32_t crc = Crc32_Compute(body.data(), body.size());

    EXPECT_EQ(content.substr(content.size() - 8, 4), "MXCK");
    EXPECT_EQ(content.substr(content.size() - 4), std::string(reinterpret_cast<const char*>(&crc), sizeof(crc)));
}

TEST_F(SmartFileTest, FailedOpenIsSticky) {
    const std::string bad_path = testing::TempDir() + "max_missing_folder/smartfile.dat";
    const uint32_t value{1};

    SmartFileWriter writer;
    EXPECT_FALSE(writer.Open(bad_path));
    EXPECT_FALSE(writer.Write(value));
    EXPECT_TRUE(writer.HasFailed());
    EXPECT_FALSE(writer.Close());
    EXPECT_FALSE(std::filesystem::exists(bad_path));
}

static void SmartFileTest_WriteAll(const std::string& path, const std::string& content) {
    std::ofstream fs(path, std::ios::binary | std::ios::trunc);

    fs << content;
}

template <typename T>
static std::string SmartFileTest_Bytes(const T& value) {
    return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
}

/* A small save-like file: the V72 version, a text, a count and two values, then the checksum trailer. */
static void SmartFileTest_WriteSample(const std::string& path) {
    SmartFileWriter writer;

    ASSERT_TRUE(writer.Open(path));
    ASSERT_TRUE(writer.Write(static_cast<uint32_t>(SmartFileFormat::V72)));
    ASSERT_TRUE(writer.Write(std::string("sample save")));
    writer.WriteObjectCount(2);
    ASSERT_TRUE(writer.Write(uint32_t{0xA5A5A5A5}));
    ASSERT_TRUE(writer.Write(uint32_t{0x5A5A5A5A}));
    ASSERT_TRUE(writer.WriteChecksumTrailer());
    ASSERT_TRUE(writer.Commit());
}

/* Reads the sample in order, \return true if every value came back. */
static bool SmartFileTest_ReadSample(SmartFileReader& reader) {
    uint32_t version{0};
    std::string text;
    uint32_t a{0};
    uint32_t b{0};

    const bool read_ok = reader.Read(version) && reader.Read(text);
    const uint32_t count = reader.ReadObjectCount();
    const bool values_ok = reader.Read(a) && reader.Read(b);

    return read_ok && values_ok && version == static_cast<uint32_t>(SmartFileFormat::V72) && text == "sample save" &&
           count == 2 && a == 0xA5A5A5A5 && b == 0x5A5A5A5A;
}

TEST_F(SmartFileTest, ChecksumMatches) {
    SmartFileTest_WriteSample(file_path);

    SmartFileReader reader;
    ASSERT_TRUE(reader.Open(file_path));
    EXPECT_EQ(reader.GetFormat(), SmartFileFormat::V72);
    EXPECT_EQ(reader.GetChecksum(), SmartFileChecksum::OK);
    EXPECT_TRUE(SmartFileTest_ReadSample(reader));
    EXPECT_FALSE(reader.HasFailed());
    EXPECT_EQ(reader.GetRemaining(), 0u);

    /* the trailer is not data */
    uint8_t extra;
    EXPECT_FALSE(reader.Read(extra));
    EXPECT_TRUE(reader.HasFailed());
}

TEST_F(SmartFileTest, ChecksumDetectsAnyChangedByte) {
    SmartFileTest_WriteSample(file_path);

    const std::string content = SmartFileTest_ReadAll(file_path);

    for (size_t i = 0; i < content.size() - 8; ++i) {
        std::string changed = content;

        changed[i] = static_cast<char>(changed[i] ^ 0x10);

        /* the format number itself must stay V71/V72 for the trailer to be looked at */
        if (i < 2) {
            continue;
        }

        SmartFileTest_WriteAll(file_path, changed);

        SmartFileReader reader;
        ASSERT_TRUE(reader.Open(file_path));
        EXPECT_EQ(reader.GetChecksum(), SmartFileChecksum::BAD) << "byte " << i;
    }
}

TEST_F(SmartFileTest, FileWithoutTrailerStillReads) {
    SmartFileTest_WriteSample(file_path);

    const std::string content = SmartFileTest_ReadAll(file_path);

    SmartFileTest_WriteAll(file_path, content.substr(0, content.size() - 8));

    SmartFileReader reader;
    ASSERT_TRUE(reader.Open(file_path));
    EXPECT_EQ(reader.GetChecksum(), SmartFileChecksum::NONE);
    EXPECT_TRUE(SmartFileTest_ReadSample(reader));
    EXPECT_FALSE(reader.HasFailed());
    EXPECT_EQ(reader.GetRemaining(), 0u);
}

TEST_F(SmartFileTest, CutFileIsDetectedAtEveryLength) {
    SmartFileTest_WriteSample(file_path);

    const std::string content = SmartFileTest_ReadAll(file_path);
    const size_t data_size = content.size() - 8;

    for (size_t length = 0; length < data_size; ++length) {
        SmartFileTest_WriteAll(file_path, content.substr(0, length));

        SmartFileReader reader;
        ASSERT_TRUE(reader.Open(file_path));
        EXPECT_FALSE(SmartFileTest_ReadSample(reader)) << "length " << length;
        EXPECT_TRUE(reader.HasFailed()) << "length " << length;
    }
}

TEST_F(SmartFileTest, HugeLengthsAreRefusedWithoutAllocation) {
    const uint32_t version = static_cast<uint32_t>(SmartFileFormat::V72);

    SmartFileTest_WriteAll(file_path, SmartFileTest_Bytes(version) + SmartFileTest_Bytes(uint32_t{0xFFFFFFF0}) + "abc");

    {
        SmartFileReader reader;
        uint32_t value;
        std::string text{"old"};

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_FALSE(reader.Read(text));
        EXPECT_TRUE(text.empty());
        EXPECT_TRUE(reader.HasFailed());
    }

    {
        SmartFileReader reader;
        uint32_t value;
        std::vector<uint8_t> buffer{1, 2, 3};

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_FALSE(reader.Read(buffer));
        EXPECT_TRUE(buffer.empty());
        EXPECT_TRUE(reader.HasFailed());
    }

    {
        SmartFileReader reader;
        uint32_t value;

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_EQ(reader.ReadObjectCount(), 0u);
        EXPECT_TRUE(reader.HasFailed());
    }
}

TEST_F(SmartFileTest, InvalidObjectReferencesGiveNull) {
    const std::string version = SmartFileTest_Bytes(static_cast<uint32_t>(SmartFileFormat::V72));
    const std::string padding(64, '\0');

    /* new object with a type index past the registered classes */
    SmartFileTest_WriteAll(file_path,
                           version + SmartFileTest_Bytes(uint32_t{1}) + SmartFileTest_Bytes(uint32_t{9999}) + padding);

    {
        SmartFileReader reader;
        uint32_t value;

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_EQ(reader.ReadObject(), nullptr);
        EXPECT_TRUE(reader.HasFailed());
    }

    /* type index 0 */
    SmartFileTest_WriteAll(file_path,
                           version + SmartFileTest_Bytes(uint32_t{1}) + SmartFileTest_Bytes(uint32_t{0}) + padding);

    {
        SmartFileReader reader;
        uint32_t value;

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_EQ(reader.ReadObject(), nullptr);
        EXPECT_TRUE(reader.HasFailed());
    }

    /* an object index that skips ahead */
    SmartFileTest_WriteAll(file_path, version + SmartFileTest_Bytes(uint32_t{5}) +
                                          SmartFileTest_Bytes(TestSmartFileObject_TypeIndex) + padding);

    {
        SmartFileReader reader;
        uint32_t value;

        ASSERT_TRUE(reader.Open(file_path));
        ASSERT_TRUE(reader.Read(value));
        EXPECT_EQ(reader.ReadObject(), nullptr);
        EXPECT_TRUE(reader.HasFailed());
    }
}

TEST_F(SmartFileTest, FailedReadsGiveZero) {
    SmartFileTest_WriteAll(file_path, SmartFileTest_Bytes(static_cast<uint32_t>(SmartFileFormat::V72)) + "x");

    SmartFileReader reader;
    uint32_t version;
    uint32_t value{0xFFFFFFFF};

    ASSERT_TRUE(reader.Open(file_path));
    ASSERT_TRUE(reader.Read(version));
    EXPECT_FALSE(reader.Read(value));
    EXPECT_EQ(value, 0u);
    EXPECT_TRUE(reader.HasFailed());

    /* sticky: later reads fail too, even if they would fit */
    uint8_t byte{0xFF};
    EXPECT_FALSE(reader.Read(byte));
    EXPECT_EQ(byte, 0u);
}

TEST_F(SmartFileTest, FormatV73AndLegacyUnitCounts) {
    EXPECT_EQ(SMLMINE, UNIT_LEGACY_END);
    EXPECT_EQ(UNIT_END, UNIT_LEGACY_END + 1);
    EXPECT_STREQ(ResourceManager_ResourceIdList[SMLMINE], "SMLMINE");
    EXPECT_STREQ(ResourceManager_ResourceIdList[UNIT_END], "UNIT_END");
    EXPECT_STREQ(ResourceManager_ResourceIdList[SC_L0001], "SC_L0001");
    EXPECT_STREQ(ResourceManager_ResourceIdList[SC_SCHEE], "SC_SCHEE");

    EXPECT_EQ(FileTeams_GetUnitCount(SmartFileFormat::V70), 93);
    EXPECT_EQ(FileTeams_GetUnitCount(SmartFileFormat::V71), 93);
    EXPECT_EQ(FileTeams_GetUnitCount(SmartFileFormat::V72), 93);
    EXPECT_EQ(FileTeams_GetUnitCount(SmartFileFormat::V73), 94);
    EXPECT_FALSE(FileTeams_IsLegacy(SmartFileFormat::V73));

    {
        SmartFileWriter writer;
        ASSERT_TRUE(writer.Open(file_path));
        ASSERT_TRUE(writer.SetFormat(static_cast<uint16_t>(SmartFileFormat::V73)));
        uint32_t version = static_cast<uint32_t>(SmartFileFormat::V73);
        uint32_t payload = 0x17200172u;
        ASSERT_TRUE(writer.Write(version));
        ASSERT_TRUE(writer.Write(payload));
        ASSERT_TRUE(writer.WriteChecksumTrailer());
        ASSERT_TRUE(writer.Close());
    }

    {
        SmartFileReader reader;
        ASSERT_TRUE(reader.Open(file_path));
        EXPECT_EQ(reader.GetFormat(), SmartFileFormat::V73);
        EXPECT_EQ(reader.GetChecksum(), SmartFileChecksum::OK);

        uint32_t version = 0;
        uint32_t payload = 0;
        ASSERT_TRUE(reader.Read(version));
        ASSERT_TRUE(reader.Read(payload));
        EXPECT_EQ(version, static_cast<uint32_t>(SmartFileFormat::V73));
        EXPECT_EQ(payload, 0x17200172u);
        EXPECT_FALSE(reader.HasFailed());
    }
}
