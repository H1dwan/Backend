#pragma once
struct UserInfo
{
	int uid;
	int gender;
	std::string name;		// 用户名
	std::string email;		// 邮箱
	std::string passwd;		// 密码
	std::string nickname;	// 昵称
	std::string icon;		// 头像的 url
	std::string back;		// 备注
	std::string desc;		// 个性签名(好友验证描述)

	// 默认构造函数
	UserInfo() : uid(0), gender(0), name(""), email(""), passwd(""), nickname(""), icon(""), back(""), desc("") {}

	// 有参构造函数
	UserInfo(int uid, int gender, const std::string& name, const std::string& email, const std::string& passwd, 
		const std::string& nickname, const std::string& icon, const std::string& back, const std::string& desc)
		: uid(uid), gender(gender), name(name), email(email), passwd(passwd), nickname(nickname), 
		icon(icon), back(back), desc(desc) {}
};

struct ApplyInfo
{
	int uid;
	int gender;
	int status;	// 添加状态(已同意/未同意)
	std::string name;
	std::string nickname;
	std::string icon;
	std::string desc;

	// 有参构造函数
	ApplyInfo(int uid, int gender, int status, const std::string& name,
		const std::string& nickname, const std::string& icon, const std::string& desc)
		: uid(uid), gender(gender), status(status), name(name), nickname(nickname), icon(icon), desc(desc) {}
};