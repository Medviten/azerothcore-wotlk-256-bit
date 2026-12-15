-- Custom: .node [note] (cs_misc.cpp): players report broken gathering nodes. go_guid/go_entry are 0 when no herb/ore
-- node or fishing pool was within 30 yards of the reporter.
CREATE TABLE IF NOT EXISTS `node_report` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `time` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `reporter` INT UNSIGNED NOT NULL,
  `map` SMALLINT UNSIGNED NOT NULL,
  `zone` INT UNSIGNED NOT NULL,
  `area` INT UNSIGNED NOT NULL,
  `phase` INT UNSIGNED NOT NULL,
  `pos_x` FLOAT NOT NULL,
  `pos_y` FLOAT NOT NULL,
  `pos_z` FLOAT NOT NULL,
  `go_guid` INT UNSIGNED NOT NULL,
  `go_entry` INT UNSIGNED NOT NULL,
  `go_x` FLOAT NOT NULL,
  `go_y` FLOAT NOT NULL,
  `go_z` FLOAT NOT NULL,
  `note` VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  KEY `idx_go_guid` (`go_guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
