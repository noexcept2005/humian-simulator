#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <regex>
#include <windows.h>
#include "nlohmann/json.hpp"
#include "base64.h"

using json = nlohmann::json;

// 从剪贴板读取文本
std::string GetClipboardText()
{
	if (!OpenClipboard(nullptr))
	{
		std::cerr << "错误: 无法打开剪贴板" << std::endl;
		return "";
	}

	HANDLE hData = GetClipboardData(CF_UNICODETEXT);
	if (hData == nullptr)
	{
		std::cerr << "错误: 剪贴板中没有文本数据" << std::endl;
		CloseClipboard();
		return "";
	}

	wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
	if (pszText == nullptr)
	{
		std::cerr << "错误: 无法锁定剪贴板数据" << std::endl;
		CloseClipboard();
		return "";
	}

	// 将宽字符转换为UTF-8
	int size = WideCharToMultiByte(CP_UTF8, 0, pszText, -1, nullptr, 0, nullptr, nullptr);
	std::string text(size, 0);
	WideCharToMultiByte(CP_UTF8, 0, pszText, -1, &text[0], size, nullptr, nullptr);

	GlobalUnlock(hData);
	CloseClipboard();

	// 去除末尾的空字符
	if (!text.empty() && text.back() == '\0')
		text.pop_back();

	return text;
}

// 解析弹幕文本，提取弹幕内容
std::vector<std::string> ParseDanmaku(const std::string& clipboardText)
{
	std::vector<std::string> messages;
	std::istringstream stream(clipboardText);
	std::string line;

	// 正则表达式匹配格式: 日期 时间 用户名: 弹幕内容
	// 例如: 2026/7/8 11:51:45 湖面的亭影: 主播你宿舍有4个人吗
	std::regex pattern(R"(^[\d/\s:]+[^:]+:\s*(.+)$)");

	while (std::getline(stream, line))
	{
		// 去除首尾空白
		line.erase(0, line.find_first_not_of(" \t\r\n"));
		line.erase(line.find_last_not_of(" \t\r\n") + 1);

		if (line.empty()) continue;

		std::smatch match;
		if (std::regex_match(line, match, pattern))
		{
			std::string message = match[1].str();

			// 去除首尾空白
			message.erase(0, message.find_first_not_of(" \t\r\n"));
			message.erase(message.find_last_not_of(" \t\r\n") + 1);

			if (!message.empty())
			{
				messages.push_back(message);
			}
		}
	}

	return messages;
}

// 读取现有的 data.json（解密）
json LoadDataJson()
{
	std::ifstream file("data.json");
	if (!file.is_open())
	{
		std::cerr << "警告: 无法打开 data.json，将创建新文件" << std::endl;
		json j;
		j["dialogues"] = json::array();
		return j;
	}

	std::string encoded;
	std::string line;
	while (std::getline(file, line))
	{
		encoded += line;
	}
	file.close();

	// 解密 base64
	std::string decrypted = base64_decode(encoded);
	json j = json::parse(decrypted);
	return j;
}

// 保存 data.json（加密）
bool SaveDataJson(const json& j)
{
	std::string jsonStr = j.dump(2, ' ', false, json::error_handler_t::replace);

	// 加密为 base64
	std::string encoded = base64_encode(jsonStr);

	std::ofstream file("data.json");
	if (!file.is_open())
	{
		std::cerr << "错误: 无法写入 data.json" << std::endl;
		return false;
	}

	file << encoded;
	file.close();
	return true;
}

// 查找弹幕的索引
int FindMessageIndex(const json& dialogues, const std::string& text)
{
	for (int i = 0; i < dialogues.size(); i++)
	{
		if (dialogues[i]["text"].get<std::string>() == text)
		{
			return i;
		}
	}
	return -1;
}

// 添加新弹幕到 data.json，并建立对话链
void ImportMessages(const std::vector<std::string>& messages)
{
	json j = LoadDataJson();
	int addedCount = 0;
	int updatedCount = 0;
	int skippedCount = 0;

	// 记录本次导入中新添加的弹幕索引
	std::vector<int> newIndices;

	for (int i = 0; i < messages.size(); i++)
	{
		const auto& msg = messages[i];
		int existingIndex = FindMessageIndex(j["dialogues"], msg);

		if (existingIndex != -1)
		{
			// 弹幕已存在
			skippedCount++;

			// 检查是否有下一条弹幕需要建立跳转
			if (i + 1 < messages.size())
			{
				const auto& nextMsg = messages[i + 1];
				int nextIndex = FindMessageIndex(j["dialogues"], nextMsg);

				// 如果下一条也存在，建立跳转关系
				if (nextIndex != -1)
				{
					// 检查是否已经有这个跳转
					bool hasTransition = false;
					for (const auto& trans : j["dialogues"][existingIndex]["next"])
					{
						if (trans["target"].get<int>() == nextIndex)
						{
							hasTransition = true;
							break;
						}
					}

					if (!hasTransition)
					{
						// 添加跳转关系
						json newTransition;
						newTransition["target"] = nextIndex;
						newTransition["probability"] = 0.85;
						j["dialogues"][existingIndex]["next"].push_back(newTransition);
						updatedCount++;
						std::cout << "更新跳转: [" << existingIndex << "] " << msg << " -> [" << nextIndex << "] " << nextMsg << std::endl;
					}
				}
			}
			continue;
		}

		// 创建新的对话条目
		json newDialogue;
		newDialogue["text"] = msg;
		newDialogue["next"] = json::array();
		newDialogue["exitProbability"] = 0.0;
		newDialogue["randomEntry"] = (i == 0); // 只有第一条可以作为随机入口
		newDialogue["weight"] = 1.0;
		newDialogue["cooldown"] = 0;

		int currentIndex = (int)j["dialogues"].size();
		j["dialogues"].push_back(newDialogue);
		newIndices.push_back(currentIndex);
		addedCount++;
		std::cout << "添加: [" << currentIndex << "] " << msg << std::endl;
	}

	// 第二遍：为新添加的弹幕建立跳转关系（反向，因为剪贴板是从新到旧）
	for (int i = 0; i < messages.size() - 1; i++)
	{
		const auto& msg = messages[i];
		const auto& nextMsg = messages[i + 1];

		// 反向建立关系：下一条 -> 当前这条
		int currentIndex = FindMessageIndex(j["dialogues"], msg);
		int nextIndex = FindMessageIndex(j["dialogues"], nextMsg);

		if (currentIndex != -1 && nextIndex != -1)
		{
			// 检查 nextIndex 是否已经有跳转到 currentIndex
			bool hasTransition = false;
			for (const auto& trans : j["dialogues"][nextIndex]["next"])
			{
				if (trans["target"].get<int>() == currentIndex)
				{
					hasTransition = true;
					break;
				}
			}

			if (!hasTransition)
			{
				// 添加跳转关系：下一条 -> 当前这条
				json newTransition;
				newTransition["target"] = currentIndex;
				newTransition["probability"] = 0.85;
				j["dialogues"][nextIndex]["next"].push_back(newTransition);

				// 只有当前索引是新添加的才计入更新数
				bool isNewlyAdded = false;
				for (int idx : newIndices)
				{
					if (idx == nextIndex)
					{
						isNewlyAdded = true;
						break;
					}
				}

				if (isNewlyAdded)
				{
					std::cout << "建立跳转: [" << nextIndex << "] -> [" << currentIndex << "]" << std::endl;
				}
				else
				{
					updatedCount++;
					std::cout << "更新跳转: [" << nextIndex << "] -> [" << currentIndex << "]" << std::endl;
				}
			}
		}
	}

	if (addedCount > 0 || updatedCount > 0)
	{
		if (SaveDataJson(j))
		{
			std::cout << "\n成功导入 " << addedCount << " 条新弹幕" << std::endl;
			if (updatedCount > 0)
			{
				std::cout << "更新 " << updatedCount << " 条跳转关系" << std::endl;
			}
		}
	}
	else
	{
		std::cout << "\n没有新弹幕需要导入" << std::endl;
	}

	if (skippedCount > 0)
	{
		std::cout << "跳过 " << skippedCount << " 条重复弹幕" << std::endl;
	}
}

// 显示菜单
void ShowMenu()
{
	std::cout << "\n========== 湖面的亭影弹幕管理器 ==========" << std::endl;
	std::cout << "1. 从剪贴板导入弹幕（自动建立对话链）" << std::endl;
	std::cout << "2. 查看弹幕总数" << std::endl;
	std::cout << "3. 生成 data_json.h 头文件" << std::endl;
	std::cout << "4. 退出" << std::endl;
	std::cout << "=========================================" << std::endl;
	std::cout << "请选择: ";
}

// 生成 data_json.h 头文件（base64 编码）
bool GenerateHeaderFile()
{
	std::ifstream jsonFile("data.json");
	if (!jsonFile.is_open())
	{
		std::cerr << "错误: 无法打开 data.json" << std::endl;
		return false;
	}

	// 读取加密的 data.json
	std::string encoded;
	std::string line;
	while (std::getline(jsonFile, line))
	{
		encoded += line;
	}
	jsonFile.close();

	std::ofstream headerFile("data_json.h");
	if (!headerFile.is_open())
	{
		std::cerr << "错误: 无法创建 data_json.h" << std::endl;
		return false;
	}

	// 写入 base64 编码的字符串
	headerFile << "const char* DATA_JSON = R\"BASE64(\n";
	headerFile << encoded << "\n";
	headerFile << ")BASE64\";\n";

	headerFile.close();

	std::cout << "成功生成 data_json.h（已加密）" << std::endl;
	return true;
}

int main()
{
	system("chcp 65001");
	system("cls");

	while (true)
	{
		ShowMenu();

		int choice;
		std::cin >> choice;
		std::cin.ignore();

		switch (choice)
		{
		case 1:
		{
			std::cout << "\n正在读取剪贴板..." << std::endl;
			std::string clipboardText = GetClipboardText();

			if (clipboardText.empty())
			{
				std::cout << "剪贴板为空或读取失败" << std::endl;
				break;
			}

			std::cout << "正在解析弹幕..." << std::endl;
			std::vector<std::string> messages = ParseDanmaku(clipboardText);

			if (messages.empty())
			{
				std::cout << "未找到有效的弹幕数据" << std::endl;
				std::cout << "请确保剪贴板中的内容格式为: 日期 时间 用户名: 弹幕内容" << std::endl;
				break;
			}

			std::cout << "找到 " << messages.size() << " 条弹幕，正在导入..." << std::endl;
			ImportMessages(messages);
			break;
		}

		case 2:
		{
			json j = LoadDataJson();
			std::cout << "\n当前弹幕总数: " << j["dialogues"].size() << std::endl;
			break;
		}

		case 3:
		{
			std::cout << "\n正在生成 data_json.h..." << std::endl;
			GenerateHeaderFile();
			break;
		}

		case 4:
			std::cout << "\n再见!" << std::endl;
			return 0;

		default:
			std::cout << "\n无效的选择，请重新输入" << std::endl;
			break;
		}

		std::cout << "\n按回车键继续...";
		std::cin.get();
		system("cls");
	}

	return 0;
}
