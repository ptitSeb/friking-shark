//  Friking Shark, a Flying Shark arcade remake.
//  Copyright (C) 2011  Javier Martin Garcia (javiermartingarcia@gmail.com)
//	
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.
//  
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//  
//  You should have received a copy of the GNU General Public License
//  along with this program.  If not, see <http://www.gnu.org/licenses/>.
//  


#include "./stdafx.h"
#include "resource.h"
#include "GameRunTimeLib.h"
#include "GameGUILib.h"
#include "GUISystems.h"
#include "MainWindow.h"

#define AVAILABLE_LEVELS 5
#define HIGH_SCORES_FILE "../Player/HighScores.cfg"
#define PLAYER_PROFILES_FILE "../Player/PlayerProfiles.cfg"

extern CSystemModuleHelper *g_pSystemModuleHelper;

CMainWindow::CMainWindow(void)
{
	m_eStage=eInterfaceStage_None;
	m_dBackgroundAlpha=0;
	m_nContinuePauseStartTime=0;
	m_bVisible=true;
	m_bMainMenuOpen=false;
}

CMainWindow::~CMainWindow(void)
{
}

bool CMainWindow::InitWindow(IGameWindow *piParent,bool bPopup)
{
	bool bResult=CGameWindowBase::InitWindow(piParent,bPopup);
	if(bResult)
	{
		CViewportWrapper viewport;
		viewport.Attach("GameGUI","Viewport");
		if(viewport.m_piViewport){viewport.m_piViewport->SetCaption("Friking Shark");}

		bResult=m_GUIConfigFile.Open("Scripts/GameGUI.cfg");

		if(bResult)
		{
			m_SoundManager.Attach("GameGUI","SoundManager");
			m_MainMenuDialog.Attach("GameGUI","MainMenu");
			m_GameMenuDialog.Attach("GameGUI","GameMenu");
			m_OptionsMenuDialog.Attach("GameGUI","OptionsMenu");
			m_AudioOptionsDialog.Attach("GameGUI","AudioOptions");
			m_GameOverDialog.Attach("GameGUI","GameOverDialog");
			m_HighScoresDialog.Attach("GameGUI","HighScoresDialog");
			m_ControlsDialog.Attach("GameGUI","ControlsDialog");			
			m_LevelOptionsDialog.Attach("GameGUI","LevelOptions");
			m_CreditsDialog.Attach("GameGUI","CreditsDialog");
			m_LoadDialog.Attach("GameGUI","LoadDialog");
			m_SaveDialog.Attach("GameGUI","SaveDialog");
			m_HighScoresTable.Create("GameGUI","CHighScoresTable","HighScoreTable");
			LoadPlayerData();
			if(m_PlayerData.m_PlayerProfile.m_piPlayerProfile==NULL)
			{
				m_PlayerData.m_PlayerProfile.Create(m_piSystem,"CPlayerProfile","");
			}
			if(BenchmarkIsActive()){m_PlayerData.m_nMasterVolume=0;}
			if(m_SoundManager.m_piSoundManager)
			{
				m_SoundManager.m_piSoundManager->SetMasterVolume(m_PlayerData.m_nMasterVolume);
				m_SoundManager.m_piSoundManager->SetGroupVolume("Music",m_PlayerData.m_nMusicVolume);
				m_SoundManager.m_piSoundManager->SetGroupVolume("SoundFX",m_PlayerData.m_nSoundFXVolume);
			}
		}
		
		if(m_piSTBackground)
		{
			m_piSTBackground->Show(true);
			m_piSTBackground->SetText("Loading...");
		}
		
		m_piGUIManager->SetFocus(this);
#ifdef __EMSCRIPTEN__
		WebPageSetPauseHandler([this](){if(IsPlaying()){PauseForGameMenu();}});
		WebPageSetHiddenHandler([this]()
		{
			if(IsPlaying()){PauseForGameMenu();}
			SavePlayerData();
		});
#endif
	}
	return bResult;
}

void CMainWindow::LoadPlayerData()
{
#ifdef __EMSCRIPTEN__
	WebPageLoadFile("HighScores",HIGH_SCORES_FILE);
	WebPageLoadFile("PlayerProfiles",PLAYER_PROFILES_FILE);
#endif
	CConfigFile highScores,playerProfiles;
	if(highScores.Open(HIGH_SCORES_FILE) && highScores.GetNode("Local"))
	{
		m_HighScoresTable.m_piSerializable->Unserialize(highScores.GetNode("Local"));
	}
	if(playerProfiles.Open(PLAYER_PROFILES_FILE) && playerProfiles.GetNode("Default"))
	{
		m_PlayerData.Unserialize(playerProfiles.GetNode("Default"));
	}
}

// Called whenever something changes that shall not get lost, because pages and crashed games don't get to Destroy().
void CMainWindow::SavePlayerData()
{
	if(BenchmarkIsActive()){return;}
	if(m_SoundManager.m_piSoundManager)
	{
		m_PlayerData.m_nMasterVolume=m_SoundManager.m_piSoundManager->GetMasterVolume();
		m_PlayerData.m_nMusicVolume=m_SoundManager.m_piSoundManager->GetGroupVolume("Music");
		m_PlayerData.m_nSoundFXVolume=m_SoundManager.m_piSoundManager->GetGroupVolume("SoundFX");
	}
	
	// New files each time, so that they don't keep what was deleted.
	CConfigFile highScores,playerProfiles;
	if(m_HighScoresTable.m_piSerializable)
	{
		m_HighScoresTable.m_piSerializable->Serialize(highScores.AddNode("Local"));
		highScores.Save(HIGH_SCORES_FILE);
	}
	m_PlayerData.Serialize(playerProfiles.AddNode("Default"));
	playerProfiles.Save(PLAYER_PROFILES_FILE);
#ifdef __EMSCRIPTEN__
	WebPageSaveFile("HighScores",HIGH_SCORES_FILE);
	WebPageSaveFile("PlayerProfiles",PLAYER_PROFILES_FILE);
#endif
}

// The player can steer, or is about to after the pause.
bool CMainWindow::IsPlaying()
{
	return m_eStage==eInterfaceStage_Playing || m_eStage==eInterfaceStage_WaitingForContinuePause;
}

// The demo is already running, next is the level, and then the game exits.
void CMainWindow::ProcessBenchmark()
{
	static EBenchmarkPhase ePhase=eBenchmarkPhase_None;
	if(ePhase==eBenchmarkPhase_None && m_eStage==eInterfaceStage_MainMenu)
	{
		BenchmarkSetPhase(ePhase=eBenchmarkPhase_Demo);
	}
	else if(ePhase==eBenchmarkPhase_Demo && m_eStage==eInterfaceStage_MainMenu && BenchmarkIsPhaseFinished())
	{
		m_PlayerData.m_CurrentGame=SGameState();
		m_PlayerData.m_CurrentGame.nLivesLeft=3;
		m_PlayerData.m_CurrentGame.nBombs=3;
		m_PlayerData.m_CurrentGame.nLevel=BenchmarkGetConfig().nLevel;
		m_PlayerData.m_CurrentGame.nCheckpoint=BenchmarkGetConfig().nCheckpoint;
		m_PlayerData.m_CurrentGame.eDifficulty=eGameDifficulty_Normal;
		m_PlayerData.m_CurrentGame.eMode=eGameMode_God;
		m_piGameInterface->StopManuallyWithCourtain();
		m_eStage=eInterfaceStage_WaitingForDemoEndCourtainLoading;
		BenchmarkSetPhase(ePhase=eBenchmarkPhase_Loading);
	}
	else if(ePhase==eBenchmarkPhase_Loading && m_eStage==eInterfaceStage_Playing)
	{
		BenchmarkSetPhase(ePhase=eBenchmarkPhase_Level);
	}
	else if(ePhase==eBenchmarkPhase_Level && BenchmarkIsPhaseFinished())
	{
		m_piGUIManager->ExitGUILoop();
	}
}

void CMainWindow::Destroy()
{
	SavePlayerData();
#ifdef __EMSCRIPTEN__
	WebPageSetPauseHandler(NULL);
	WebPageSetHiddenHandler(NULL);
#endif
	m_SoundManager.Detach();
	CGameWindowBase::Destroy();
}

void CMainWindow::OnDraw(IGenericRender *piRender)
{
	if(BenchmarkIsActive()){ProcessBenchmark();}
	if(m_eStage==eInterfaceStage_None)
	{
		m_eStage=eInterfaceStage_Initializing;
	}
	else if(m_eStage==eInterfaceStage_Initializing)
	{
		if(m_piGameInterface)
		{
			m_piGameInterface->InitializeGameSystem();
			m_piGameInterface->LoadScenario("./Background.ges");
			m_piGameInterface->StartDemo();
			m_piSTBackground->SetText("");
		}
		m_eStage=eInterfaceStage_MainMenu;
#ifdef __EMSCRIPTEN__
		WebPageStarted();
#endif
	}
	else if(m_eStage==eInterfaceStage_MainMenu && !m_bMainMenuOpen && !BenchmarkIsActive())
	{
		OpenMainMenu();
	}
	else if(m_eStage==eInterfaceStage_WaitingForDemoEndCourtain)
	{
		m_piSTBackground->SetText("");
		
		char sFile[200];
		sprintf(sFile,"Level%d.ges",m_PlayerData.m_CurrentGame.nLevel+1);
		
		SHighScoreRow sHighScore;
		if(m_HighScoresTable.m_piHighScoresTable){sHighScore=m_HighScoresTable.m_piHighScoresTable->GetRow(0);}
		m_eStage=eInterfaceStage_Playing;
		m_piGUIManager->ShowMouseCursor(false);
		m_piSTBackground->Show(false);
		m_piGameInterface->SetHighScore(sHighScore.nScore);
		
		m_piGameInterface->LoadScenario(sFile);
		m_piGameInterface->StartGame(m_PlayerData.m_PlayerProfile.m_piPlayerProfile,&m_PlayerData.m_CurrentGame);
		SavePlayerData();
	}
	else if(m_eStage==eInterfaceStage_LaunchNextLevel)
	{
		char sFile[200];
		sprintf(sFile,"Level%d.ges",m_PlayerData.m_CurrentGame.nLevel+1);
		m_eStage=eInterfaceStage_Playing;
		m_piGUIManager->ShowMouseCursor(false);
		m_piSTBackground->SetText("");
		m_piSTBackground->Show(false);
		m_piGameInterface->LoadScenario(sFile);
		m_piGameInterface->StartGame(m_PlayerData.m_PlayerProfile.m_piPlayerProfile,&m_PlayerData.m_CurrentGame);
		SavePlayerData();
	}
	else if(m_eStage==eInterfaceStage_WaitingForContinuePause)
	{
		if(m_nContinuePauseStartTime+3000<GetTimeStamp())
		{
			m_eStage=eInterfaceStage_Playing;
			m_piGameInterface->Freeze(false);
			m_piSTBackground->Show(false);
			m_piSTBackground->SetText("");
		}
		else if(m_nContinuePauseStartTime+2000<GetTimeStamp())
		{
			m_piSTBackground->SetText("Ready in 1");
		}
		else if(m_nContinuePauseStartTime+1000<GetTimeStamp())
		{
			m_piSTBackground->SetText("Ready in 2");
		}
	}
#ifdef __EMSCRIPTEN__
	WebPageSetPlaying(IsPlaying());
#endif
	CGameWindowBase::OnDraw(piRender);
}

void CMainWindow::OnKeyDown(int nKey,bool *pbProcessed)
{
	if(m_eStage==eInterfaceStage_WaitingForContinuePause)
	{
		m_eStage=eInterfaceStage_Playing;
		m_piGameInterface->Freeze(false);
		m_piSTBackground->Show(false);
		m_piSTBackground->SetText("");
		
		if(nKey==GK_ESCAPE){*pbProcessed=true;return;}
	}
	
	if(nKey==GK_ESCAPE)
	{
		*pbProcessed=true;
		if(m_eStage==eInterfaceStage_MainMenu && !m_bMainMenuOpen)
		{
			OpenMainMenu();
		}
		else if(m_eStage==eInterfaceStage_Playing)
		{
			PauseForGameMenu();
		}
	}
}

void CMainWindow::OpenMainMenu()
{
	m_bMainMenuOpen=true;
	m_MainMenuDialog.m_piMainMenu->Show(this,m_PlayerData.m_CurrentGame.nLevel!=-1,m_PlayerData.m_vSavedGames.size()!=0,
		[this](eMainMenuAction eAction){ProcessMainMenuAction(eAction);});
}

// If the stage is still the main menu, it is opened again in the next frame.
void CMainWindow::CloseMainMenu()
{
	m_bMainMenuOpen=false;
	m_piGUIManager->SetFocus(this);
}

void CMainWindow::ProcessMainMenuAction(eMainMenuAction eAction)
{
	if(eAction==eMainMenuAction_Exit)
	{
		m_eStage=eInterfaceStage_WaitingForExitCourtain;
		m_piGameInterface->StopManuallyWithCourtain();
		CloseMainMenu();
	}
	else if(eAction==eMainMenuAction_Load)
	{
		m_LoadDialog.m_piLoadDialog->LoadGame(this,&m_PlayerData.m_vSavedGames,&m_PlayerData.m_CurrentGame,[this](bool bSelected)
		{
			if(bSelected)
			{
				m_piGameInterface->StopManuallyWithCourtain();
				m_eStage=eInterfaceStage_WaitingForDemoEndCourtainLoading;
			}
			CloseMainMenu();
		});
	}
	else if(eAction==eMainMenuAction_Continue)
	{
		m_piGameInterface->StopManuallyWithCourtain();
		m_eStage=eInterfaceStage_WaitingForDemoEndCourtainLoading;
		CloseMainMenu();
	}	
	else if(eAction==eMainMenuAction_HighScores)
	{
		m_HighScoresDialog.m_piHighScoresDialog->ShowScores(this,m_HighScoresTable.m_piHighScoresTable,-1,true,[this](){CloseMainMenu();});
	}			
	else if(eAction==eMainMenuAction_Credits)
	{
		m_CreditsDialog.m_piDialog->ExecuteAsync(this,[this](int nResult){CloseMainMenu();});
	}
	else if(eAction==eMainMenuAction_Options)
	{
		OpenOptionsMenu([this](){CloseMainMenu();});
	}
	else if(eAction==eMainMenuAction_NewGame)
	{
		m_LevelOptionsDialog.m_piLevelOptions->SelectOptions(this,&m_PlayerData.m_eLastMode,&m_PlayerData.m_eLastDifficulty,&m_PlayerData.m_nLastLevel,[this](bool bSelected)
		{
			if(bSelected)
			{
				m_PlayerData.m_CurrentGame=SGameState();
				m_PlayerData.m_CurrentGame.nLivesLeft=3;
				m_PlayerData.m_CurrentGame.nBombs=3;
				m_PlayerData.m_CurrentGame.nWeapon=0;
				m_PlayerData.m_CurrentGame.nLevel=m_PlayerData.m_nLastLevel;
				m_PlayerData.m_CurrentGame.nCheckpoint=-1;
				m_PlayerData.m_CurrentGame.nPoints=0;
				m_PlayerData.m_CurrentGame.eDifficulty=m_PlayerData.m_eLastDifficulty;
				m_PlayerData.m_CurrentGame.eMode=m_PlayerData.m_eLastMode;
				m_piGameInterface->StopManuallyWithCourtain();
				m_eStage=eInterfaceStage_WaitingForDemoEndCourtainLoading;
			}
			CloseMainMenu();
		});
	}
	else
	{
		CloseMainMenu();
	}
}

void CMainWindow::OpenOptionsMenu(std::function<void()> fOnBack)
{
	m_OptionsMenuDialog.m_piOptionsMenu->Show(this,[this,fOnBack](eOptionsMenuAction eAction)
	{
		if(eAction==eOptionsMenuAction_Controls)
		{
			m_ControlsDialog.m_piControlsDialog->SelectControls(this,m_PlayerData.m_PlayerProfile.m_piPlayerProfile,[this,fOnBack](){OpenOptionsMenu(fOnBack);});
		}
		else if(eAction==eOptionsMenuAction_Audio)
		{
			m_AudioOptionsDialog.m_piAudioOptions->Show(this,[this,fOnBack](){OpenOptionsMenu(fOnBack);});
		}
		else
		{
			SavePlayerData();
			fOnBack();
		}
	});
}

void CMainWindow::PauseForGameMenu()
{
	m_piSTBackground->Show(true);
	m_piSTBackground->SetText("");
	m_piGUIManager->ShowMouseCursor(true);
	m_piGameInterface->Freeze(true);
	m_eStage=eInterfaceStage_GameMenu;
	OpenGameMenu();
}

void CMainWindow::OpenGameMenu()
{
	m_GameMenuDialog.m_piGameMenu->Show(this,[this](eGameMenuAction eAction){ProcessGameMenuAction(eAction);});
}

void CMainWindow::ProcessGameMenuAction(eGameMenuAction eAction)
{
	if(eAction==eGameMenuAction_EndGame)
	{
		ConfirmDialogAsync("End current game?","Friking shark",eMessageDialogType_Warning,[this](bool bConfirmed)
		{
			if(!bConfirmed){OpenGameMenu();return;}
			m_eStage=eInterfaceStage_WaitingForManualGameEndCourtain;
			m_piGameInterface->StopManuallyWithCourtain();
			m_piGUIManager->SetFocus(this);
		});
	}
	else if(eAction==eGameMenuAction_Save)
	{
		m_SaveDialog.m_piSaveDialog->SaveGame(this,&m_PlayerData.m_CurrentGame,&m_PlayerData.m_vSavedGames,[this](bool bSaved)
		{
			if(bSaved)
			{
				SavePlayerData();
				ContinueGame();
			}
			else{OpenGameMenu();}
		});
	}
	else if(eAction==eGameMenuAction_Options)
	{
		OpenOptionsMenu([this](){OpenGameMenu();});
	}
	else 
	{
		ContinueGame();
	}
}

void CMainWindow::ContinueGame()
{
	if(!m_piGameInterface->IsPaused() && m_piGameInterface->IsPlayerInControl())
	{
		m_eStage=eInterfaceStage_WaitingForContinuePause;
		m_piSTBackground->Show(true);
		m_piSTBackground->SetText("Ready in 3");
		m_nContinuePauseStartTime=GetTimeStamp();
	}
	else
	{
		m_eStage=eInterfaceStage_Playing;
		m_piGameInterface->Freeze(false);
		m_piSTBackground->Show(m_piGameInterface->IsPaused());
		m_piSTBackground->SetText(m_piGameInterface->IsPaused()?"Paused":"");
	}
	m_piGUIManager->ShowMouseCursor(false);
	m_piGUIManager->SetFocus(this);
}

void CMainWindow::OnGameOverCourtainClosed()
{
	m_eStage=eInterfaceStage_MainMenu;
	m_piGameInterface->StopGame();
	m_piGameInterface->CloseScenario();
	m_piGameInterface->LoadScenario("./Background.ges");
	m_piGameInterface->StartDemo();
	m_piSTBackground->Show(true);
}

void CMainWindow::OnScenarioFinished(eScenarioFinishedReason eReason)
{
	SGameState sGameState;
	m_piGameInterface->GetGameState(&sGameState);
	m_piGUIManager->ShowMouseCursor(true);
	m_piGameInterface->Freeze(true);
	if(eReason!=eScenarioFinishedReason_Completed)
	{
		m_PlayerData.m_CurrentGame=SGameState();
		m_piSTBackground->Show(true);
		m_eStage=eInterfaceStage_GameOver;
		m_GameOverDialog.m_piDialog->ExecuteAsync(this,[this,sGameState](int nResult){ShowHighScoresAfterGame(sGameState);});
	}
	else
	{
		m_piGameInterface->Freeze(false);
		m_PlayerData.m_CurrentGame.nPoints=sGameState.nPoints;
		m_PlayerData.m_CurrentGame.nLivesLeft=sGameState.nLivesLeft;
		m_PlayerData.m_CurrentGame.nWeapon=sGameState.nWeapon;
		m_PlayerData.m_CurrentGame.nBombs=3;
		m_PlayerData.m_CurrentGame.nLevel++;
		m_PlayerData.m_CurrentGame.nCheckpoint=-1;
		
		if(m_PlayerData.m_CurrentGame.nLevel>=AVAILABLE_LEVELS)
		{
			m_PlayerData.m_CurrentGame.nLevel=1;
			if(m_PlayerData.m_CurrentGame.eDifficulty<eGameDifficulty_VeryHard)
				{m_PlayerData.m_CurrentGame.eDifficulty=(EGameDifficulty)((int)m_PlayerData.m_CurrentGame.eDifficulty+1);}
		}
		m_eStage=eInterfaceStage_LaunchNextLevel;
		m_piSTBackground->Show(true);
		m_piSTBackground->SetText("Loading...");
		m_piGameInterface->StopGame();
		m_piGameInterface->CloseScenario();
	}
}

void CMainWindow::ShowHighScoresAfterGame(SGameState sGameState)
{
	m_piGameInterface->Freeze(false);
	m_eStage=eInterfaceStage_HighScores;

	SHighScoreRow row;
	row.sName="<type your name>";
	row.eDifficulty=sGameState.eDifficulty;
	row.nScore=sGameState.nPoints;
	
	int nRow=m_HighScoresTable.m_piHighScoresTable?m_HighScoresTable.m_piHighScoresTable->AddRow(row):-1;
	m_piSTBackground->Show(false);
	m_HighScoresDialog.m_piHighScoresDialog->ShowScores(this,m_HighScoresTable.m_piHighScoresTable,nRow,false,[this]()
	{
		SavePlayerData();
		m_piGameInterface->FinishGameOver();
	});
}

void CMainWindow::OnWantFocus(bool *pbWant){*pbWant=true;}

void CMainWindow::OnManualStopCourtainClosed()
{
	if(!m_piGameInterface){return;}
	
	if(m_eStage==eInterfaceStage_WaitingForDemoEndCourtainLoading)
	{
		m_piSTBackground->SetText("Loading...");
		m_eStage=eInterfaceStage_WaitingForDemoEndCourtain;
	}
	else if(m_eStage==eInterfaceStage_WaitingForManualGameEndCourtain)
	{
		m_piGameInterface->Freeze(false);
		m_piGameInterface->StopGame();
		m_piGameInterface->CloseScenario();
		m_piGameInterface->LoadScenario("./Background.ges");
		m_piGameInterface->StartDemo();
		m_eStage=eInterfaceStage_MainMenu;
	}
	else if(m_eStage==eInterfaceStage_WaitingForExitCourtain)
	{
		m_eStage=eInterfaceStage_Exit;
		m_piGUIManager->ExitGUILoop();
	}
}

void CMainWindow::OnPaused(bool bPaused)
{
	if(bPaused)
	{
		m_piSTBackground->SetText("Paused");
		m_piSTBackground->Show(true);
	}
	else
	{
		m_piSTBackground->SetText("");
		m_piSTBackground->Show(false);
	}
}


void CMainWindow::OnCheckpoint()
{
	SGameState sGameState;
	m_piGameInterface->GetGameState(&sGameState);
	m_PlayerData.m_CurrentGame.nPoints=sGameState.nPoints;
	m_PlayerData.m_CurrentGame.nLivesLeft=sGameState.nLivesLeft;
	m_PlayerData.m_CurrentGame.nWeapon=sGameState.nWeapon;
	m_PlayerData.m_CurrentGame.nBombs=sGameState.nBombs;
	m_PlayerData.m_CurrentGame.nCheckpoint=sGameState.nCheckpoint;
	SavePlayerData();
}


void CMainWindow::OnPlayerKilled()
{
	SGameState sGameState;
	m_piGameInterface->GetGameState(&sGameState);
	m_PlayerData.m_CurrentGame.nPoints=sGameState.nPoints;
	m_PlayerData.m_CurrentGame.nLivesLeft=sGameState.nLivesLeft;
	m_PlayerData.m_CurrentGame.nWeapon=sGameState.nWeapon;
	m_PlayerData.m_CurrentGame.nBombs=sGameState.nBombs;
	m_PlayerData.m_CurrentGame.nCheckpoint=sGameState.nCheckpoint;
	SavePlayerData();
}
