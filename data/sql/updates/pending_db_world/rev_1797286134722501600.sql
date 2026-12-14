-- Custom: Cataclysm's Archaeology (WHE F-150, src/server/game/Skills/Archaeology.h). The tables start empty, which
-- leaves Archaeology off; F-150 fills them from the Cataclysm DBCs and TDB.
CREATE TABLE IF NOT EXISTS `archaeology_branches` (
  `Id` SMALLINT UNSIGNED NOT NULL COMMENT 'ResearchBranch.dbc',
  `FragmentItem` INT UNSIGNED NOT NULL COMMENT 'the item behind the fragment currency',
  `KeystoneItem` INT UNSIGNED NOT NULL DEFAULT 0,
  `FindObject` INT UNSIGNED NOT NULL COMMENT 'gameobject_template chest a survey turns up',
  PRIMARY KEY (`Id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE IF NOT EXISTS `archaeology_projects` (
  `Id` SMALLINT UNSIGNED NOT NULL COMMENT 'ResearchProject.dbc',
  `Branch` SMALLINT UNSIGNED NOT NULL,
  `Rarity` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 common, 1 rare (solved once)',
  `ReqSkill` SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  `Fragments` INT UNSIGNED NOT NULL,
  `Keystones` TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT 'keystone sockets, 12 fragments each',
  `Spell` INT UNSIGNED NOT NULL COMMENT 'the solve spell, creating the artifact',
  PRIMARY KEY (`Id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE IF NOT EXISTS `archaeology_sites` (
  `Id` SMALLINT UNSIGNED NOT NULL COMMENT 'ResearchSite.dbc',
  `MapId` INT UNSIGNED NOT NULL,
  `ReqSkill` SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  `MinLevel` TINYINT UNSIGNED NOT NULL DEFAULT 0,
  `Branch` SMALLINT UNSIGNED NOT NULL COMMENT 'the race its finds belong to',
  PRIMARY KEY (`Id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE IF NOT EXISTS `archaeology_site_points` (
  `SiteId` SMALLINT UNSIGNED NOT NULL,
  `Idx` TINYINT UNSIGNED NOT NULL,
  `X` FLOAT NOT NULL,
  `Y` FLOAT NOT NULL,
  PRIMARY KEY (`SiteId`, `Idx`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci COMMENT='dig site outlines (QuestPOIPoint.dbc)';
