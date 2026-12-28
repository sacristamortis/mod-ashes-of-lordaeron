-- The Ashes of Lordaeron: writes the campaign's rows again at the next start of the server.
-- Run it on the world database after an update of mod-individual-progression, whose SQL puts some of them back.
-- Characters and finished quests are not touched.

DELETE FROM `updates` WHERE `name` LIKE 'zz\_ashes\_of\_lordaeron\_%';
