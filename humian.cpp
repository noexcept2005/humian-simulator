#include <conio.h>
#include <ctime>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <algorithm>
#include <windows.h>
#include "nlohmann/json.hpp"
#include "data_json.h"
#include "base64.h"

using json = nlohmann::json;

struct Theme
{
	int r;
	int g;
	int b;
};

Theme theme;

int contribution = 0; // 贡献值

std::mt19937 rng((unsigned)time(nullptr));

double Random01()
{
	static std::uniform_real_distribution<double> dist(0.0, 1.0);
	return dist(rng);
}

int RandomInt(int l, int r)
{
	std::uniform_int_distribution<int> dist(l, r);
	return dist(rng);
}

int Clamp(int x)
{
	if(x<0) return 0;
	if(x>255) return 255;
	return x;
}

std::string GetRankBadge()
{
	if (contribution >= 70)
	{
		// 榜一 - 红色带抖动
		int r = Clamp(220 + RandomInt(-15, 15));
		int g = Clamp(20 + RandomInt(-10, 10));
		int b = Clamp(20 + RandomInt(-10, 10));
		return "\033[38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m[榜一]\033[0m ";
	}
	else if (contribution >= 50)
	{
		// 榜二 - 橙红色带抖动
		int r = Clamp(255 + RandomInt(-10, 0));
		int g = Clamp(100 + RandomInt(-15, 15));
		int b = Clamp(30 + RandomInt(-10, 10));
		return "\033[38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m[榜二]\033[0m ";
	}
	else if (contribution >= 30)
	{
		// 榜三 - 橙色带抖动
		int r = Clamp(255 + RandomInt(-10, 0));
		int g = Clamp(150 + RandomInt(-15, 15));
		int b = Clamp(50 + RandomInt(-10, 10));
		return "\033[38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m[榜三]\033[0m ";
	}
	return "";
}

void EnableANSI()
{
	HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
	
	DWORD mode;
	GetConsoleMode(h, &mode);
	
	mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
	
	SetConsoleMode(h, mode);
}

struct Transition
{
	int target;
	double probability;
};

struct Dialogue
{
	std::string text;
	
	std::vector<Transition> next;
	
	double exitProbability = 0.0;
	
	bool randomEntry = true;
	
	double weight = 1.0;     // 被随机抽中的权重
	
	int cooldown = 0;        // 最近几句内不能再次抽到
};

void PrintMessage(const Dialogue& d)
{
	// 输出榜单标识
	std::cout << GetRankBadge();

	int r = Clamp(theme.r + RandomInt(-15,15));
	int g = Clamp(theme.g + RandomInt(-15,15));
	int b = Clamp(theme.b + RandomInt(-15,15));

	std::cout
	<< "\033[38;2;"
	<< r << ";"
	<< g << ";"
	<< b
	<< "m";

	std::cout << "(V 6) 湖面的亭影";

	std::cout << "\033[0m";

	std::cout << ": ";

	std::cout << d.text << std::endl;

	// 增加贡献值
	contribution++;
}

int main()
{
	// 从硬编码的 JSON 数据解析对话
	std::vector<Dialogue> dialogues;

	// 解密 base64 编码的数据
	std::string encoded(DATA_JSON);
	// 移除可能的空白字符
	encoded.erase(std::remove_if(encoded.begin(), encoded.end(), [](char c) {
		return c == '\n' || c == '\r' || c == ' ' || c == '\t';
	}), encoded.end());

	std::string decrypted = base64_decode(encoded);

	if (decrypted.empty())
	{
		std::cerr << "错误: 解密数据为空" << std::endl;
		return 1;
	}

	json j = json::parse(decrypted);

	for (const auto& item : j["dialogues"])
	{
		Dialogue d;
		d.text = item["text"].get<std::string>();
		d.exitProbability = item["exitProbability"].get<double>();
		d.randomEntry = item["randomEntry"].get<bool>();
		d.weight = item["weight"].get<double>();
		d.cooldown = item["cooldown"].get<int>();

		for (const auto& trans : item["next"])
		{
			Transition t;
			t.target = trans["target"].get<int>();
			t.probability = trans["probability"].get<double>();
			d.next.push_back(t);
		}

		dialogues.push_back(d);
	}
	
	// 收集所有随机入口
	std::vector<int> entries;
	
	for (int i = 0; i < dialogues.size(); i++)
	{
		if (dialogues[i].randomEntry)
			entries.push_back(i);
	}
	
	int current = entries[RandomInt(0, (int)entries.size() - 1)];

	system("chcp 65001");
	system("title humian simulator");
	system("cls");

	// 初始化贡献值
	contribution = RandomInt(0, 10);

	std::cout << "\n\n湖面的亭影 进入直播间\n";

	theme.r = RandomInt(120,255);
	theme.g = RandomInt(120,255);
	theme.b = RandomInt(120,255);

	EnableANSI();
	
	while (true)
	{
		_getch();
		
		PrintMessage(dialogues[current]);
		
		if (Random01() < dialogues[current].exitProbability)
		{
			std::cout << "\n湖面的亭影 离开直播间\n";
			break;
		}
		
		if (Random01() < 0.1) {
			std::cout << "\n湖面的亭影 为主播点赞了\n";
			contribution += 3;
		}
		
		bool jumped = false;
		
		for (const auto& t : dialogues[current].next)
		{
			if (Random01() < t.probability)
			{
				current = t.target;
				jumped = true;
				break;
			}
		}
		
		if (!jumped)
		{
			current = entries[RandomInt(0, (int)entries.size() - 1)];
		}
	}
	
	return 0;
}
