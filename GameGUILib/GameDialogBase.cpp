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
#include "GameWindowBase.h"
#include "GameDialogBase.h"

CGameDialogBase::CGameDialogBase(void)
{
	m_bExecuting=false;
	m_bEnding=false;
	m_piOldFocus=NULL;
	m_nDialogResult=DIALOG_OK;
}

CGameDialogBase::~CGameDialogBase(void)
{
}

bool CGameDialogBase::StartDialog(IGameWindow *piParent)
{
	IGameGUIManager *piManager=piParent?piParent->GetGUIManager():NULL;
	IGameWindow *piOldFocus=piManager?piManager->GetFocusedWindow():NULL;
	REL(piManager);

	m_bEnding=false;
	m_nDialogResult=DIALOG_CANCEL;
	if(!CGameWindowBase::InitWindow(piParent,true))
	{
		REL(piOldFocus);
		return false;
	}
	m_bExecuting=true;
	m_piOldFocus=piOldFocus;
	m_piGUIManager->SetFocus(this);
	OnInitDialog();
	Show(true);
	return true;
}

void CGameDialogBase::FinishDialog()
{
	Show(false);
	OnEndDialog();

	IGameGUIManager *piManager=ADD(m_piGUIManager);
	IGameWindow *piOldFocus=m_piOldFocus;
	m_piOldFocus=NULL;
	m_bExecuting=false;
	CGameWindowBase::DestroyWindow();

	if(piManager)
	{
		IGameGUIButton *piButton=QI(IGameGUIButton,piOldFocus);
		bool bSoundsEnabled=piButton?piButton->AreSoundsEnabled():false;
		if(piButton){piButton->DisableSounds();}
		piManager->SetFocus(piOldFocus);
		if(piButton && bSoundsEnabled){piButton->EnableSounds();}
		REL(piButton);
	}
	REL(piOldFocus);
	REL(piManager);
}

int	CGameDialogBase::Execute(IGameWindow *piParent)
{
	if(!StartDialog(piParent)){return DIALOG_CANCEL;}
	m_piGUIManager->EnterGUILoop();
	FinishDialog();
	return m_nDialogResult;
}

void CGameDialogBase::ExecuteAsync(IGameWindow *piParent,std::function<void(int)> fOnDone)
{
	if(!StartDialog(piParent)){fOnDone(DIALOG_CANCEL);return;}
	m_fOnDone=fOnDone;
}

void CGameDialogBase::DestroyWindow()
{
	// Only if the game ends while the dialog is open.
	if(m_bExecuting)
	{
		m_bExecuting=false;
		m_fOnDone=nullptr;
		REL(m_piOldFocus);
	}
	CGameWindowBase::DestroyWindow();
}

void CGameDialogBase::EndDialog(int nResult)
{
	if(!m_fOnDone)
	{
		m_nDialogResult=nResult;
		m_piGUIManager->ExitGUILoop();
		return;
	}
	if(m_bEnding){return;}
	m_bEnding=true;
	m_nDialogResult=nResult;
	m_piGUIManager->RunOnNextFrame([this]()
	{
		std::function<void(int)> fOnDone;
		fOnDone.swap(m_fOnDone);
		FinishDialog();
		// Last, it may open this dialog again.
		if(fOnDone){fOnDone(m_nDialogResult);}
	});
}

void CGameDialogBase::OnInitDialog()
{
}

void CGameDialogBase::OnEndDialog()
{
}

void CGameDialogBase::OnWantFocus(bool *pbWant){*pbWant=true;}

void CGameDialogBase::OnKeyDown(int nKey,bool *pbProcessed)
{
	if(nKey==GK_ESCAPE)
	{
		EndDialog(DIALOG_CANCEL);
		(*pbProcessed)=true;
	}
	else if(nKey==GK_RETURN)
	{
		EndDialog(DIALOG_OK);
		(*pbProcessed)=true;
	}
	else
	{
		CGameWindowBase::OnKeyDown(nKey,pbProcessed);
	}
}
