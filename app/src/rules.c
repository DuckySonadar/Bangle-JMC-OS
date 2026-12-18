/*
 * What the watch does with each iPhone notification. Edit this table and
 * rebuild; there is no settings screen for it (yet).
 *
 *   RULE_ASK      pop up with a buzz and offer the iPhone's actions:
 *                 answer / decline for a call, clear for a message
 *   RULE_SHOW     pop up with a buzz; a press closes it
 *   RULE_QUIET    into the inbox only, without a pop-up or a buzz
 *   RULE_DECLINE  send the negative action straight away (decline the call,
 *                 clear the notification); it never reaches the watch's inbox
 *
 * The first matching line wins. app is a bundle identifier (exact match) or
 * NULL for any app; cat is a NOTE_CAT_* value or ANY_CAT. Notifications iOS
 * marks as silent never buzz, whatever the rule.
 */
#include "rules.h"

#include <stddef.h>
#include <string.h>

#define ANY_CAT 0xFF

static const struct {
	const char *app;
	uint8_t cat;
	uint8_t rule;
} table[] = {
	/* Per-app rules go first. Examples:
	 * {"com.example.SpamCaller", NOTE_CAT_INCOMING_CALL, RULE_DECLINE},
	 * {"com.apple.news", ANY_CAT, RULE_QUIET},
	 */

	/* Then by category. */
	{NULL, NOTE_CAT_INCOMING_CALL, RULE_ASK},
	{NULL, NOTE_CAT_MISSED_CALL, RULE_SHOW},
	{NULL, NOTE_CAT_VOICEMAIL, RULE_SHOW},
	{NULL, NOTE_CAT_SOCIAL, RULE_ASK},
	{NULL, NOTE_CAT_SCHEDULE, RULE_ASK},
	{NULL, NOTE_CAT_EMAIL, RULE_SHOW},
	{NULL, NOTE_CAT_NEWS, RULE_QUIET},
	{NULL, NOTE_CAT_ENTERTAINMENT, RULE_QUIET},
	{NULL, NOTE_CAT_FINANCE, RULE_QUIET},
	{NULL, NOTE_CAT_FITNESS, RULE_SHOW},
	{NULL, NOTE_CAT_LOCATION, RULE_SHOW},
	/* Most third-party apps post as "other". */
	{NULL, ANY_CAT, RULE_SHOW},
};

enum rule rules_for(const char *app_id, uint8_t cat)
{
	for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
		if (table[i].app && strcmp(table[i].app, app_id) != 0) {
			continue;
		}
		if (table[i].cat != ANY_CAT && table[i].cat != cat) {
			continue;
		}
		return (enum rule)table[i].rule;
	}
	return RULE_SHOW;
}
