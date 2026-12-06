#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <dirent.h>
#include <cstring>
#include <cstdlib>
#include <sys/stat.h>
#include <iomanip>

#include "../inc/ConfigParser.hpp"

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

void runConfigTest(const std::string &filepath, TestResult &result) {
	ConfigParser parser;
	try {
		parser.parse(filepath);
		result.didPass = true;
	} catch (const std::exception &e) {
		result.didPass = false;
		result.errorMessage = e.what();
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

int main(void) {
	std::vector<TestResult> results;
	std::vector<std::string> validFiles;
	std::vector<std::string> invalidFiles;

	std::string basePath = "../fixtures/config";

	getFilesInDirectory(basePath + "/valid", validFiles);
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
