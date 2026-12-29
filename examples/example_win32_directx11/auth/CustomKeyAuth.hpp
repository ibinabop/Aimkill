#pragma once
#include <windows.h>
#include <string>
#include <memory>
#include <mutex>
#include <ctime>
#include "AuthlyX.h"
#include "auth.hpp"

// NULL auth bridge backed by the AuthlyX V3 C++ SDK.
// Keeps the CustomAuth::Login / CustomAuth::Register call surface used by the
// UI while populating the shared KeyAuth::api data container (AuthApp).
namespace CustomAuth
{
    inline constexpr const char* g_appKey = "null_7c5971e8a91c4d06ec380a2aa5fabdb14c7a341d4a26b3eb";
    inline constexpr const char* g_appVersion = "1.0.0";

    namespace detail
    {
        inline std::mutex& ApiMutex()
        {
            static std::mutex m;
            return m;
        }

        inline std::unique_ptr<authlyx::AuthlyX>& ApiInstance()
        {
            static std::unique_ptr<authlyx::AuthlyX> instance;
            return instance;
        }

        inline bool& ApiInitialized()
        {
            static bool initialized = false;
            return initialized;
        }

        inline authlyx::stop_source& StopSource()
        {
            static authlyx::stop_source source;
            return source;
        }

        // Caller must hold ApiMutex().
        inline authlyx::AuthlyX* EnsureInitialized(std::string& errorMessage)
        {
            if (ApiInstance() && ApiInitialized())
                return ApiInstance().get();

            try
            {
                authlyx::options opts = authlyx::defaultOptions(g_appKey, g_appVersion);
                opts.update_prompt = false; // never pop a modal update box from the overlay

                ApiInstance() = std::make_unique<authlyx::AuthlyX>(std::move(opts));
                authlyx::result r = ApiInstance()->initialize(StopSource().get_token()).get();
                if (!r.ok())
                {
                    errorMessage = r.message.empty() ? "Unable to connect to auth server." : r.message;
                    ApiInstance().reset();
                    ApiInitialized() = false;
                    return nullptr;
                }

                ApiInitialized() = true;
                return ApiInstance().get();
            }
            catch (const authlyx::error& e)
            {
                errorMessage = e.what();
            }
            catch (const std::exception& e)
            {
                errorMessage = e.what();
            }
            catch (...)
            {
                errorMessage = "Unable to connect to auth server.";
            }

            ApiInstance().reset();
            ApiInitialized() = false;
            return nullptr;
        }

        inline void FillApp(KeyAuth::api& app, const authlyx::user_data& ud, const std::string& fallbackUsername)
        {
            std::string displayName = ud.Username;
            if (displayName.empty())
                displayName = ud.Email;
            if (displayName.empty())
                displayName = fallbackUsername;
            if (displayName.empty())
                displayName = ud.Plan.empty() ? "NULL User" : (ud.Plan + " User");

            app.user_data.username = displayName;
            app.user_data.ip = ud.IpAddress;
            app.user_data.hwid = !ud.Hwid.empty() ? ud.Hwid : ud.SID;
            app.user_data.createdate = ud.RegisteredAt;
            app.user_data.lastlogin = ud.LastLogin;

            app.user_data.subscriptions.clear();
            KeyAuth::api::subscriptions_class sub;
            sub.name = !ud.Plan.empty() ? ud.Plan : (!ud.Subscription.empty() ? ud.Subscription : "NULL");

            long long expiryUnix = 4102444800LL; // 2100-01-01, treated as lifetime
            if (!ud.IsLifetime)
            {
                const long long now = static_cast<long long>(std::time(nullptr));
                if (ud.DaysLeft > 0)
                    expiryUnix = now + static_cast<long long>(ud.DaysLeft) * 86400LL;
                else
                    expiryUnix = now;
            }
            sub.expiry = std::to_string(expiryUnix);
            app.user_data.subscriptions.push_back(sub);
        }
    }

    inline bool Init(KeyAuth::api& app)
    {
        std::lock_guard<std::mutex> lock(detail::ApiMutex());
        std::string err;
        if (detail::EnsureInitialized(err) != nullptr)
        {
            app.response.success = true;
            app.response.message = "Initialized Online";
            return true;
        }
        app.response.success = false;
        app.response.message = err;
        return false;
    }

    inline std::string GetHWID()
    {
        HW_PROFILE_INFOA hwProfileInfo;
        if (GetCurrentHwProfileA(&hwProfileInfo))
            return std::string(hwProfileInfo.szHwProfileGuid);
        return "DEFAULT_HWID";
    }

    inline bool Login(KeyAuth::api& app, const std::string& username, const std::string& password, std::string& outMessage)
    {
        auto fail = [&](const std::string& msg) -> bool
        {
            outMessage = msg.empty() ? "Login failed." : msg;
            app.response.success = false;
            app.response.message = outMessage;
            return false;
        };

        if (username.empty() || password.empty())
            return fail("Please enter username and password.");

        std::lock_guard<std::mutex> lock(detail::ApiMutex());
        std::string initErr;
        authlyx::AuthlyX* sdk = detail::EnsureInitialized(initErr);
        if (!sdk)
            return fail(initErr.empty() ? "Unable to connect to auth server." : initErr);

        try
        {
            authlyx::result r = sdk->login(username, password, detail::StopSource().get_token()).get();
            if (!r.ok())
                return fail(r.message.empty() ? "Invalid username or password." : r.message);

            try
            {
                (void)sdk->saveOfflineAccess(detail::StopSource().get_token()).get();
            }
            catch (...)
            {
            }

            const authlyx::user_data ud = sdk->userData();
            detail::FillApp(app, ud, username);
            app.response.success = true;
            app.response.message = r.message.empty() ? "Logged in!" : r.message;
            outMessage = app.response.message;
            return true;
        }
        catch (const authlyx::error& e)
        {
            return fail(e.what());
        }
        catch (const std::exception& e)
        {
            return fail(e.what());
        }
        catch (...)
        {
            return fail("Login failed.");
        }
    }

    inline bool Register(KeyAuth::api& app, const std::string& username, const std::string& password, const std::string& key, std::string& outMessage)
    {
        auto fail = [&](const std::string& msg) -> bool
        {
            outMessage = msg.empty() ? "Registration failed." : msg;
            app.response.success = false;
            app.response.message = outMessage;
            return false;
        };

        if (username.empty() || password.empty() || key.empty())
            return fail("Please fill username, password, and key.");

        std::lock_guard<std::mutex> lock(detail::ApiMutex());
        std::string initErr;
        authlyx::AuthlyX* sdk = detail::EnsureInitialized(initErr);
        if (!sdk)
            return fail(initErr.empty() ? "Unable to connect to auth server." : initErr);

        try
        {
            authlyx::result r = sdk->registerUser(username, password, key, detail::StopSource().get_token()).get();
            if (!r.ok())
                return fail(r.message.empty() ? "Registration failed." : r.message);

            try
            {
                (void)sdk->saveOfflineAccess(detail::StopSource().get_token()).get();
            }
            catch (...)
            {
            }

            const authlyx::user_data ud = sdk->userData();
            detail::FillApp(app, ud, username);
            app.response.success = true;
            app.response.message = r.message.empty() ? "Account registered!" : r.message;
            outMessage = app.response.message;
            return true;
        }
        catch (const authlyx::error& e)
        {
            return fail(e.what());
        }
        catch (const std::exception& e)
        {
            return fail(e.what());
        }
        catch (...)
        {
            return fail("Registration failed.");
        }
    }

    inline void Shutdown()
    {
        std::lock_guard<std::mutex> lock(detail::ApiMutex());
        try
        {
            detail::StopSource().request_stop();
        }
        catch (...)
        {
        }
        if (detail::ApiInstance())
        {
            try
            {
                detail::ApiInstance()->close();
            }
            catch (...)
            {
            }
            detail::ApiInstance().reset();
        }
        detail::ApiInitialized() = false;
    }
}
