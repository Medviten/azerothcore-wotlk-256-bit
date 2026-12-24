-- Custom: QuestSortID as INT, for zone ids above 32767 (WHE F-161 Turtle areas 61000+); the core reads it as int32
ALTER TABLE `quest_template` MODIFY COLUMN `QuestSortID` INT NOT NULL DEFAULT 0;
