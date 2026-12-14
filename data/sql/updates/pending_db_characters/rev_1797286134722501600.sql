-- Custom: Cataclysm's Archaeology (WHE F-150, src/server/game/Skills/Archaeology.h): a character's dig sites (four
-- per continent: slot = continent * 4 + n), active project per branch and solved artifacts
CREATE TABLE IF NOT EXISTS `character_archaeology_sites` (
  `guid` INT UNSIGNED NOT NULL,
  `slot` TINYINT UNSIGNED NOT NULL,
  `site` SMALLINT UNSIGNED NOT NULL,
  `finds` TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (`guid`, `slot`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE IF NOT EXISTS `character_archaeology_projects` (
  `guid` INT UNSIGNED NOT NULL,
  `branch` SMALLINT UNSIGNED NOT NULL,
  `project` SMALLINT UNSIGNED NOT NULL,
  PRIMARY KEY (`guid`, `branch`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE IF NOT EXISTS `character_archaeology_completed` (
  `guid` INT UNSIGNED NOT NULL,
  `project` SMALLINT UNSIGNED NOT NULL,
  `first_time` INT UNSIGNED NOT NULL,
  `count` INT UNSIGNED NOT NULL DEFAULT 1,
  PRIMARY KEY (`guid`, `project`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
