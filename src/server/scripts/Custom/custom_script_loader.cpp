/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// This is where scripts' loading functions should be declared:
// void MyExampleScript()
void AddSC_zeppelin_goblin_start();
void AddSC_zeppelin_goblin_creatures();
void AddSC_gilneas_start(); // Custom: F-130 Gilneas start zone
void AddSC_wandering_isle_start(); // Custom: F-134 Wandering Isle start
void AddSC_wandering_isle(); // Custom: F-134 Wandering Isle scripts
void AddSC_exiles_reach_start(); // Custom: F-137 Exile's Reach start
void AddSC_exiles_reach(); // Custom: F-137 Exile's Reach scripts
void AddSC_mardum(); // Custom: F-179 Mardum, the Demon Hunter's opening
void AddSC_monk_spell_scripts(); // Custom: WHE F-004, the Monk's spell scripts

// The name of this function should match:
// void Add${NameOfDirectory}Scripts()
void AddCustomScripts()
{
    // MyExampleScript()
    AddSC_zeppelin_goblin_start();
    AddSC_zeppelin_goblin_creatures();
    AddSC_gilneas_start();
    AddSC_wandering_isle_start();
    AddSC_wandering_isle();
    AddSC_exiles_reach_start();
    AddSC_exiles_reach();
    AddSC_mardum();
    AddSC_monk_spell_scripts();
}
