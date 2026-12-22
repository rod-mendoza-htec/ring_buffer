#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

namespace {

constexpr char kInputPath[] = "cli_test_input.txt";
constexpr char kOutputPath[] = "cli_test_events.bin";
constexpr char kDumpPath[] = "cli_test_dump.txt";
constexpr char kStdoutPath[] = "cli_test_stdout.txt";
constexpr char kStderrPath[] = "cli_test_stderr.txt";

std::string shell_quote(const std::string& value) {
    std::string quoted = "'";
    for (char character : value) {
        if (character == '\'') {
            quoted += "'\\''";
        } else {
            quoted += character;
        }
    }
    quoted += '\'';
    return quoted;
}

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file),
                       std::istreambuf_iterator<char>());
}

bool write_file(const std::string& path, const std::string& contents) {
    std::ofstream file(path, std::ios::binary);
    file << contents;
    return static_cast<bool>(file);
}

int run(const std::string& arguments) {
    const std::string command =
        shell_quote(EVENTREC_EXECUTABLE) + " " + arguments +
        " > " + shell_quote(kStdoutPath) + " 2> " + shell_quote(kStderrPath);
    return std::system(command.c_str());
}

std::string record_arguments(std::size_t capacity, const std::string& policy) {
    return "record --capacity " + std::to_string(capacity) + " --policy " + policy +
           " --output " + shell_quote(kOutputPath) + " < " + shell_quote(kInputPath);
}

}

class CliTest : public ::testing::Test {
protected:
    void TearDown() override {
        std::remove(kInputPath);
        std::remove(kOutputPath);
        std::remove(kDumpPath);
        std::remove(kStdoutPath);
        std::remove(kStderrPath);
    }
};

TEST_F(CliTest, RecordDumpAndStats) {
    const std::string event = "100 info 7 compiler initialized\n";
    ASSERT_TRUE(write_file(kInputPath, event));
    ASSERT_EQ(run(record_arguments(4096, "reject")), 0) << read_file(kStderrPath);

    ASSERT_EQ(run("dump " + shell_quote(kOutputPath)), 0) << read_file(kStderrPath);
    EXPECT_EQ(read_file(kStdoutPath), event);

    ASSERT_EQ(run("stats " + shell_quote(kOutputPath)), 0) << read_file(kStderrPath);
    EXPECT_NE(read_file(kStdoutPath).find("capacity: 4096\n"), std::string::npos);
    EXPECT_NE(read_file(kStdoutPath).find("event count: 1\n"), std::string::npos);
    EXPECT_NE(read_file(kStdoutPath).find("used bytes: 35\n"), std::string::npos);
    EXPECT_NE(read_file(kStdoutPath).find("free bytes: 4061\n"), std::string::npos);
    EXPECT_NE(read_file(kStdoutPath).find("policy: reject\n"), std::string::npos);
    ASSERT_EQ(run("verify " + shell_quote(kOutputPath)), 0) << read_file(kStderrPath);
    EXPECT_EQ(read_file(kStdoutPath), "Valid file.\n");
}

TEST_F(CliTest, OverflowPolicies) {
    ASSERT_TRUE(write_file(kInputPath, "1 info 1 a\n2 info 1 b\n3 info 1 c\n"));
    ASSERT_EQ(run(record_arguments(32, "drop")), 0) << read_file(kStderrPath);
    EXPECT_NE(read_file(kStderrPath).find("Dropped 1 oldest"), std::string::npos);
    ASSERT_EQ(run("dump " + shell_quote(kOutputPath)), 0);
    EXPECT_EQ(read_file(kStdoutPath), "2 info 1 b\n3 info 1 c\n");

    ASSERT_TRUE(write_file(kInputPath, "1 info 1 a\n2 info 1 b\n"));
    std::remove(kOutputPath);
    EXPECT_NE(run(record_arguments(16, "reject")), 0);
    EXPECT_NE(read_file(kStderrPath).find("Line 2:"), std::string::npos);
}

TEST_F(CliTest, EmptyInputCreatesEmptyFile) {
    ASSERT_TRUE(write_file(kInputPath, ""));
    ASSERT_EQ(run(record_arguments(64, "reject")), 0) << read_file(kStderrPath);
    ASSERT_EQ(run("dump " + shell_quote(kOutputPath)), 0);
    EXPECT_TRUE(read_file(kStdoutPath).empty());
    ASSERT_EQ(run("stats " + shell_quote(kOutputPath)), 0);
    EXPECT_NE(read_file(kStdoutPath).find("event count: 0\n"), std::string::npos);
}

TEST_F(CliTest, MalformedEventFieldsFailWithLineNumber) {
    for (const char* event : {
             "invalid info 1 message\n",
             "100 fatal 1 message\n",
             "100 info 65536 message\n"}) {
        ASSERT_TRUE(write_file(kInputPath, event));
        std::remove(kOutputPath);
        EXPECT_NE(run(record_arguments(4096, "reject")), 0);
        EXPECT_NE(read_file(kStderrPath).find("Line 1:"), std::string::npos);
    }
}

TEST_F(CliTest, ArgumentsUnknownCommandAndHelp) {
    EXPECT_NE(run(""), 0);
    EXPECT_NE(run("unknown"), 0);
    EXPECT_NE(run("dump"), 0);

    ASSERT_EQ(run("help"), 0);
    EXPECT_NE(read_file(kStdoutPath).find("eventrec record"), std::string::npos);
    ASSERT_EQ(run("--help"), 0);
    EXPECT_NE(read_file(kStdoutPath).find("eventrec verify"), std::string::npos);
}

TEST_F(CliTest, VerifyRejectsCorruptedFile) {
    ASSERT_TRUE(write_file(kInputPath, "100 info 7 event\n"));
    ASSERT_EQ(run(record_arguments(4096, "reject")), 0);

    std::fstream file(kOutputPath, std::ios::in | std::ios::out | std::ios::binary);
    ASSERT_TRUE(file);
    file.seekg(-1, std::ios::end);
    char checksum_byte = 0;
    file.get(checksum_byte);
    file.seekp(-1, std::ios::end);
    file.put(static_cast<char>(checksum_byte ^ 1));
    ASSERT_TRUE(file);
    file.close();

    EXPECT_NE(run("verify " + shell_quote(kOutputPath)), 0);
    EXPECT_NE(read_file(kStderrPath).find("Invalid event file"), std::string::npos);
}