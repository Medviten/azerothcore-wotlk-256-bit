-- WHE achievement criteria ids pass 65535 (explore criteria from 161000, ids like 1610209): the smallint column
-- rejected their progress ("Out of range value for column 'criteria'"), so it was never saved.
ALTER TABLE `character_achievement_progress` MODIFY `criteria` INT UNSIGNED NOT NULL;
