#include <iostream>
#include <fstream>
#include <sstream>
#include "base64.h"

int main()
{
	system("chcp 65001 & cls");
	
	// 读取 data.json
	std::ifstream inFile("data.json");
	if (!inFile.is_open())
	{
		std::cerr << "错误: 无法打开 data.json" << std::endl;
		return 1;
	}

	std::stringstream buffer;
	buffer << inFile.rdbuf();
	std::string content = buffer.str();
	inFile.close();

	std::cout << "原始文件大小: " << content.size() << " 字节" << std::endl;

	// 加密为 base64
	std::string encoded = base64_encode(content);

	std::cout << "加密后大小: " << encoded.size() << " 字节" << std::endl;

	// 写回 data.json
	std::ofstream outFile("data.json");
	if (!outFile.is_open())
	{
		std::cerr << "错误: 无法写入 data.json" << std::endl;
		return 1;
	}

	outFile << encoded;
	outFile.close();

	std::cout << "成功加密 data.json" << std::endl;

	// 生成 data_json.h
	std::ofstream headerFile("data_json.h");
	if (headerFile.is_open())
	{
		headerFile << "const char* DATA_JSON = R\"BASE64(\n";
		headerFile << encoded << "\n";
		headerFile << ")BASE64\";\n";
		headerFile.close();
		std::cout << "成功生成 data_json.h" << std::endl;
	}

	return 0;
}
