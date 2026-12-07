#include <iostream>
#include <vector>
#include <string>
#include <dirent.h>
#include <cstdlib>
#include <sys/stat.h>
#include <iomanip>
#include <fstream>
#include <sstream>

#include "config_parser/ConfigParser.hpp"
#include "config_parser/ConfigDebug.hpp"

struct TestResult {
	std::string filepath;
	bool shouldPass;
	bool didPass;
	std::string errorMessage;

	TestResult(const std::string &path, bool expected)
		: filepath(path), shouldPass(expected), didPass(false), errorMessage("") {}
};

bool isConfigFile(const std::string &filename) {
	size_t dotPos = filename.rfind('.');
	if (dotPos == std::string::npos)
		return false;
	return filename.substr(dotPos) == ".conf";
}

void getFilesInDirectory(const std::string &dirPath, std::vector<std::string> &files) {
	DIR *dir = opendir(dirPath.c_str());
	if (!dir)
		return;

	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		std::string filename = entry->d_name;
		if (filename[0] == '.')
			continue;

		std::string fullPath = dirPath + "/" + filename;
		struct stat st;
		if (stat(fullPath.c_str(), &st) == 0) {
			if (S_ISREG(st.st_mode) && isConfigFile(filename)) {
				files.push_back(fullPath);
			}
		}
	}
	closedir(dir);
}

void printHeader() {
	std::cout << std::string(80, '=') << std::endl;
	std::cout << "    CONFIG PARSER TEST REPORT" << std::endl;
	std::cout << std::string(80, '=') << std::endl;
	std::cout << std::endl;
}

void printTestResult(const TestResult &result, int testNum) {
	std::string status = (result.didPass == result.shouldPass) ? "✓ PASS" : "✗ FAIL";
	std::string expectation = result.shouldPass ? "(should pass)" : "(should fail)";

	std::cout << "[" << std::setw(3) << testNum << "] " << status << "  "
		<< expectation << std::endl;
	std::cout << "       File: " << result.filepath << std::endl;

	if (result.didPass != result.shouldPass) {
		std::cout << "       Expected: " << (result.shouldPass ? "PASS" : "FAIL") << std::endl;
		std::cout << "       Actual: " << (result.didPass ? "PASS" : "FAIL") << std::endl;
		if (!result.errorMessage.empty()) {
			std::cout << "       Error: " << result.errorMessage << std::endl;
		}
	}
	std::cout << std::endl;
}

// ../../fixtures/config/valid/x.conf -> expected/valid/x.out
std::string expectedPathFor(const std::string &filepath) {
	size_t slash = filepath.rfind('/');
	size_t parentSlash = filepath.rfind('/', slash - 1);
	std::string dirName = filepath.substr(parentSlash + 1, slash - parentSlash - 1);
	std::string baseName = filepath.substr(slash + 1);
	baseName = baseName.substr(0, baseName.rfind('.'));
	return "expected/" + dirName + "/" + baseName + ".out";
}

bool readFile(const std::string &path, std::string &content) {
	std::ifstream file(path.c_str());
	if (!file.is_open())
		return false;
	std::ostringstream buffer;
	buffer << file.rdbuf();
	content = buffer.str();
	return true;
}

// 最初に食い違う行を "line N: expected '...', got '...'" の形で返す。一致なら空文字
std::string firstDifference(const std::string &expected, const std::string &actual) {
	std::istringstream expectedStream(expected);
	std::istringstream actualStream(actual);
	std::string expectedLine;
	std::string actualLine;
	int lineNum = 0;

	while (true) {
		bool hasExpected = static_cast<bool>(std::getline(expectedStream, expectedLine));
		bool hasActual = static_cast<bool>(std::getline(actualStream, actualLine));
		lineNum++;
		if (!hasExpected && !hasActual)
			return "";
		if (!hasExpected || !hasActual || expectedLine != actualLine) {
			std::ostringstream msg;
			msg << "line " << lineNum << ": expected '"
				<< (hasExpected ? expectedLine : std::string("<EOF>")) << "', got '"
				<< (hasActual ? actualLine : std::string("<EOF>")) << "'";
			return msg.str();
		}
	}
}

void runConfigTest(const std::string &filepath, TestResult &result) {
	ConfigParser parser;
	try {
		parser.parse(filepath);
		result.didPass = true;
	} catch (const std::exception &e) {
		result.didPass = false;
		result.errorMessage = e.what();
		return;
	}

	// パースできないファイル(無効な設定)は構造体の内容を検証しない
	if (!result.shouldPass)
		return;

	std::ostringstream actual;
	printServerConfigs(parser.getServers(), actual);

	std::string expectedPath = expectedPathFor(filepath);
	std::string expected;
	if (!readFile(expectedPath, expected)) {
		result.didPass = false;
		result.errorMessage = "expected output file not found: " + expectedPath;
		return;
	}

	std::string diff = firstDifference(expected, actual.str());
	if (!diff.empty()) {
		result.didPass = false;
		result.errorMessage = "struct output mismatch at " + diff;
	}
}

void printSummary(const std::vector<TestResult> &results) {
	int totalTests = results.size();
	int passed = 0;
	int failed = 0;

	for (size_t i = 0; i < results.size(); i++) {
		if (results[i].didPass == results[i].shouldPass) {
			passed++;
		} else {
			failed++;
		}
	}

	std::cout << std::string(80, '=') << std::endl;
	std::cout << "    SUMMARY" << std::endl;
	std::cout << std::string(80, '=') << std::endl;
	std::cout << "Total Tests:  " << totalTests << std::endl;
	std::cout << "Passed:       " << passed << std::endl;
	std::cout << "Failed:       " << failed << std::endl;
	std::cout << "Success Rate: " << std::fixed << std::setprecision(1)
		<< (totalTests > 0 ? (100.0 * passed / totalTests) : 0) << "%" << std::endl;
	std::cout << std::string(80, '=') << std::endl;
}

// ./test_config <file.conf> : パース結果の構造体を出力する(デバッグ用)
// ./test_config             : fixtures 配下の全ケースを検証する
int main(int argc, char **argv) {
	if (argc >= 2) {
		ConfigParser parser;
		try {
			parser.parse(argv[1]);
		} catch (const std::exception &e) {
			std::cerr << "Parse error: " << e.what() << std::endl;
			return EXIT_FAILURE;
		}
		printServerConfigs(parser.getServers(), std::cout);
		return EXIT_SUCCESS;
	}

	std::vector<TestResult> results;
	std::vector<std::string> validFiles;
	std::vector<std::string> invalidFiles;

	std::string basePath = "../../fixtures/config";

	getFilesInDirectory(basePath + "/valid", validFiles);
	getFilesInDirectory(basePath + "/edge-cases", validFiles);
	getFilesInDirectory(basePath + "/invalid", invalidFiles);

	printHeader();

	std::cout << "Testing VALID config files (should all pass)" << std::endl;
	std::cout << std::string(80, '-') << std::endl;

	for (size_t i = 0; i < validFiles.size(); i++) {
		TestResult result(validFiles[i], true);
		runConfigTest(validFiles[i], result);
		results.push_back(result);
		printTestResult(result, results.size());
	}

	std::cout << std::endl;
	std::cout << "Testing INVALID config files (should all fail)" << std::endl;
	std::cout << std::string(80, '-') << std::endl;

	for (size_t i = 0; i < invalidFiles.size(); i++) {
		TestResult result(invalidFiles[i], false);
		runConfigTest(invalidFiles[i], result);
		results.push_back(result);
		printTestResult(result, results.size());
	}

	std::cout << std::endl;
	printSummary(results);

	int failureCount = 0;
	for (size_t i = 0; i < results.size(); i++) {
		if (results[i].didPass != results[i].shouldPass) {
			failureCount++;
		}
	}

	return (failureCount > 0) ? EXIT_FAILURE : EXIT_SUCCESS;
}
