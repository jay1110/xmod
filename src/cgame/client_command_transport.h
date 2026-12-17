#pragma once
void CG_ResetAutomaticCommands();
void CG_PumpAutomaticCommands();
bool CG_AutomaticCommandsReady();
void CG_ConfirmAutomaticCommands(unsigned epoch, unsigned sequence);
