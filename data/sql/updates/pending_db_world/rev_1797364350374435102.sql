-- Custom: .node help text
DELETE FROM `command` WHERE `name` = 'node';
INSERT INTO `command` (`name`, `security`, `help`) VALUES
('node', 0, 'Syntax: .node [$note]\nReport a broken gathering node (floating, underground, out of reach) near you. Saves your position and the nearest herb, ore or fishing node within 30 yards.');
