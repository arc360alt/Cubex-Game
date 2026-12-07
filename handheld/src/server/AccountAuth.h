#ifndef NET_MINECRAFT_SERVER__AccountAuth_H__
#define NET_MINECRAFT_SERVER__AccountAuth_H__

// Only the dedicated server links sqlite3 (see dedicated_server/CMakeLists.txt),
// so this header must only ever be included under STANDALONE_SERVER.
#include <sqlite3.h>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <random>
#include <map>
#include <vector>

// Verifies a login against the account database created/maintained by
// backend/server.py (see backend/accounts.db). This talks to the same SQLite
// file directly instead of going over HTTP, since the game server and the
// account backend normally run on the same machine.
class AccountAuth {
public:
	// Returns true if `token` belongs to an account whose username matches
	// `claimedName` (case-insensitively). On success, `outCanonicalName` is set
	// to the exact-case username stored in the account record (used as the
	// player's name from then on so player-data files stay consistently tied
	// to one account regardless of what case the client sent), and `outUuid`
	// is set to that account's stable uuid. Accounts created before the uuid
	// column existed are lazily backfilled with a fresh one right here, so
	// simply joining a server is enough to get one even if the player never
	// revisits the account backend directly.
	static bool verify(const std::string& dbPath, const std::string& token,
	                    const std::string& claimedName, std::string& outCanonicalName,
	                    std::string& outUuid)
	{
		if (dbPath.empty() || token.empty())
			return false;

		sqlite3* db = NULL;
		// Read-write: may need to backfill a uuid (see above).
		if (sqlite3_open_v2(dbPath.c_str(), &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
			if (db) sqlite3_close(db);
			return false;
		}

		static const char* SQL = "SELECT id, username, uuid FROM accounts WHERE token = ?";
		sqlite3_stmt* stmt = NULL;
		bool ok = false;
		int accountId = -1;

		if (sqlite3_prepare_v2(db, SQL, -1, &stmt, NULL) == SQLITE_OK) {
			sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);
			if (sqlite3_step(stmt) == SQLITE_ROW) {
				accountId = sqlite3_column_int(stmt, 0);
				const unsigned char* nameText = sqlite3_column_text(stmt, 1);
				const unsigned char* uuidText = sqlite3_column_text(stmt, 2);
				std::string dbUsername = nameText ? reinterpret_cast<const char*>(nameText) : "";
				std::string dbUuid = uuidText ? reinterpret_cast<const char*>(uuidText) : "";

				if (!dbUsername.empty() && lowerCopy(dbUsername) == lowerCopy(claimedName)) {
					outCanonicalName = dbUsername;
					outUuid = dbUuid;
					ok = true;
				}
			}
			sqlite3_finalize(stmt);

			if (ok && outUuid.empty()) {
				outUuid = generateUuidV4();
				backfillUuid(db, accountId, outUuid);
			}
		}

		sqlite3_close(db);
		return ok;
	}

	// One session per account, across every server using this database: a
	// login claims the account's row in `sessions` with a fresh token (taking
	// it over from wherever it was), and each server keeps checking that the
	// rows of its players still hold its tokens. When one doesn't, that player
	// has logged in somewhere else and gets kicked here.

	// Claim the account for a new session; returns its token ("" on failure).
	static std::string claimSession(const std::string& dbPath, const std::string& uuid, const std::string& server) {
		if (dbPath.empty() || uuid.empty()) return "";
		sqlite3* db = openSessions(dbPath);
		if (!db) return "";
		std::string token = generateUuidV4();
		sqlite3_stmt* stmt = NULL;
		bool ok = false;
		if (sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO sessions (uuid, token, server, updated) VALUES (?, ?, ?, strftime('%s','now'))", -1, &stmt, NULL) == SQLITE_OK) {
			sqlite3_bind_text(stmt, 1, uuid.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_text(stmt, 2, token.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_text(stmt, 3, server.c_str(), -1, SQLITE_TRANSIENT);
			ok = sqlite3_step(stmt) == SQLITE_DONE;
			sqlite3_finalize(stmt);
		}
		sqlite3_close(db);
		return ok ? token : "";
	}

	// Of these (uuid, token) sessions, which have been taken over by a login elsewhere?
	static std::vector<std::string> findTakenOverSessions(const std::string& dbPath, const std::map<std::string, std::string>& sessions) {
		std::vector<std::string> taken;
		if (dbPath.empty() || sessions.empty()) return taken;
		sqlite3* db = openSessions(dbPath);
		if (!db) return taken;   // can't tell: leave everyone be
		sqlite3_stmt* stmt = NULL;
		if (sqlite3_prepare_v2(db, "SELECT token FROM sessions WHERE uuid = ?", -1, &stmt, NULL) == SQLITE_OK) {
			for (std::map<std::string, std::string>::const_iterator it = sessions.begin(); it != sessions.end(); ++it) {
				sqlite3_reset(stmt);
				sqlite3_bind_text(stmt, 1, it->first.c_str(), -1, SQLITE_TRANSIENT);
				if (sqlite3_step(stmt) == SQLITE_ROW) {
					const unsigned char* t = sqlite3_column_text(stmt, 0);
					if (t && it->second != reinterpret_cast<const char*>(t))
						taken.push_back(it->first);
				}
			}
			sqlite3_finalize(stmt);
		}
		sqlite3_close(db);
		return taken;
	}

	// The player left: free the account (unless a newer session already has it).
	static void releaseSession(const std::string& dbPath, const std::string& uuid, const std::string& token) {
		if (dbPath.empty() || uuid.empty() || token.empty()) return;
		sqlite3* db = openSessions(dbPath);
		if (!db) return;
		sqlite3_stmt* stmt = NULL;
		if (sqlite3_prepare_v2(db, "DELETE FROM sessions WHERE uuid = ? AND token = ?", -1, &stmt, NULL) == SQLITE_OK) {
			sqlite3_bind_text(stmt, 1, uuid.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_text(stmt, 2, token.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_step(stmt);
			sqlite3_finalize(stmt);
		}
		sqlite3_close(db);
	}

	static std::string newServerId() { return generateUuidV4(); }

private:
	static sqlite3* openSessions(const std::string& dbPath) {
		sqlite3* db = NULL;
		if (sqlite3_open_v2(dbPath.c_str(), &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
			if (db) sqlite3_close(db);
			return NULL;
		}
		sqlite3_busy_timeout(db, 500);   // another server may be writing
		sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS sessions (uuid TEXT PRIMARY KEY, token TEXT NOT NULL, server TEXT, updated INTEGER)", NULL, NULL, NULL);
		return db;
	}

	static std::string lowerCopy(const std::string& s) {
		std::string out(s);
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return std::tolower(c); });
		return out;
	}

	static void backfillUuid(sqlite3* db, int accountId, const std::string& uuid) {
		if (accountId < 0) return;
		sqlite3_stmt* stmt = NULL;
		if (sqlite3_prepare_v2(db, "UPDATE accounts SET uuid = ? WHERE id = ?", -1, &stmt, NULL) == SQLITE_OK) {
			sqlite3_bind_text(stmt, 1, uuid.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_int(stmt, 2, accountId);
			sqlite3_step(stmt);
			sqlite3_finalize(stmt);
		}
	}

	static std::string generateUuidV4() {
		std::random_device rd;
		std::mt19937_64 gen(rd());
		std::uniform_int_distribution<uint64_t> dist;
		uint64_t hi = dist(gen);
		uint64_t lo = dist(gen);
		// Set version (4) and variant bits per RFC 4122.
		hi = (hi & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
		lo = (lo & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;
		char buf[37];
		snprintf(buf, sizeof(buf), "%08x-%04x-%04x-%04x-%012llx",
		         (unsigned int)(hi >> 32), (unsigned int)((hi >> 16) & 0xFFFF), (unsigned int)(hi & 0xFFFF),
		         (unsigned int)(lo >> 48), (unsigned long long)(lo & 0xFFFFFFFFFFFFULL));
		return std::string(buf);
	}
};

#endif /*NET_MINECRAFT_SERVER__AccountAuth_H__*/
