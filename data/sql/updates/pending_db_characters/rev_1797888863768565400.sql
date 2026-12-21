-- Custom: .node reports get a done flag, so handled reports can be told apart from new ones
-- (UPDATE node_report SET done = 1 WHERE id IN (...)).
ALTER TABLE `node_report` ADD COLUMN `done` TINYINT UNSIGNED NOT NULL DEFAULT 0 AFTER `note`;
