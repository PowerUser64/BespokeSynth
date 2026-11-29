/**
    bespoke synth, a software modular synthesizer
    Copyright (C) 2021 Ryan Challinor (contact: awwbees@gmail.com)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
**/

//
// FaustConnector.cpp
//

#include "FaustConnector.h"

#include "ChannelBuffer.h"
#include "Checkbox.h"
#include "FaustDSP.h"
#include "FileStream.h"
#include "IAudioReceiver.h"
#include "ModularSynth.h" // save/load
#include "OpenFrameworksPort.h"
#include "Profiler.h" // profiling
#include "SynthGlobals.h"
#include "ofxJSONElement.h"
#include <cassert>
#include <string>

FaustConnector::~FaustConnector() {};

FaustConnector::FaustConnector()
: IAudioProcessor(gBufferSize)
, IDrawableModule(mUiMinWidth, mUiMinHeight)
, mDspUi(mUiOriginX, mUiOriginY + mUiControlsHeight + mUiLayoutSpacing, this, this, this)
, mDspDoubleBuf(
  FaustDSP(gDefaultFaustProgram()),
  FaustDSP(gDefaultFaustProgram()))
{
}

// TODO(Blake): Faust modules need to be initialized before we can say how much IO they have
bool FaustConnector::AcceptsAudio() { return true; }
bool FaustConnector::AcceptsNotes() { return false; }
bool FaustConnector::AcceptsPulses() { return false; }

IDrawableModule* FaustConnector::Create()
{
   FaustConnector* ret = new FaustConnector();
   return ret;
}

void FaustConnector::LoadFaustScriptFromDataPath(std::string loadPath)
{
   LoadFaustScriptFromFile(ofToDataPath(loadPath));
}

void FaustConnector::LoadFaustScriptFromFile(std::string loadPath)
{
   juce::File dspFile(loadPath);
   assert(dspFile.existsAsFile());
   std::string dspString = dspFile.loadFileAsString().toStdString();
   mEditMode = false;
   mDspEditorBox->SetText(dspString);

   UpdateDspName(loadPath);

   UpdateDspFromString(dspString);
}

void FaustConnector::UpdateDspName(std::string path)
{
   std::vector<std::string> tokens = ofSplitString(path, GetPathSeparator());
   mDspName = tokens[tokens.size() - 1];
   ofStringReplace(mDspName, ".dsp", "");
}

std::string FaustConnector::GetTitleLabel() const
{
   if (mDspName != "")
   {
      return "faust: " + mDspName;
   }
   return "faust";
}

void FaustConnector::CreateUIControls()
{
   IDrawableModule::CreateUIControls();

   mDspEditorBox = new CodeEntry(this, "dsp editor", 0, 100, 300, 300);

   mUiEditCheckbox = new Checkbox(this, "edit", mUiOriginX, mUiOriginY, &mEditMode);
}

void FaustConnector::LoadLayout(const ofxJSONElement& moduleInfo)
{
   std::string dspString = mModuleSaveData.LoadString("dsp editor", moduleInfo, gDefaultFaustProgram());
   mDspEditorBox->SetText(dspString);

   if (!moduleInfo["DspSaveData"].isNull())
   {
      mDspIr.mIrIsInitialized = moduleInfo["DspSaveData"]["IR"]["mIrIsInitialized"].asBool();
      mDspIr.mIsLlvmOptimized = moduleInfo["DspSaveData"]["IR"]["mIsLlvmOptimized"].asBool();
      mDspIr.mLlvmTarget = moduleInfo["DspSaveData"]["IR"]["mLlvmTarget"].asString();
      mDspIr.mDspString = moduleInfo["DspSaveData"]["IR"]["mDspString"].asString();
      mDspIr.mIr = moduleInfo["DspSaveData"]["IR"]["mIr"].asString();
      UpdateDspFromIr();
   }
}

void FaustConnector::SaveLayout(ofxJSONElement& moduleInfo)
{
   { // IR
      ofxJSONElement dsp;
      dsp["IR"]["mIrIsInitialized"] = mDspIr.mIrIsInitialized;
      dsp["IR"]["mIsLlvmOptimized"] = mDspIr.mIsLlvmOptimized;
      dsp["IR"]["mLlvmTarget"] = mDspIr.mLlvmTarget;
      dsp["IR"]["mDspString"] = mDspIr.mDspString;
      dsp["IR"]["mIr"] = mDspIr.mIr;
      dsp["version"] = GetModuleSaveStateRev();
      moduleInfo["DspSaveData"] = dsp;
   }
}

void FaustConnector::LoadState(FileStreamIn& in, int rev)
{
   IDrawableModule::LoadState(in, rev);

   mDspEditorBox->Publish();
   UpdateDspFromEditorBox();
}

void FaustConnector::UpdateDspFromEditorBox()
{
   UpdateDspFromString(mDspEditorBox->GetText(true));
}

void FaustConnector::UpdateDspFromString(std::string dspString)
{
   mDspDoubleBuf.GetBackBuffer().UpdateDspFromString(dspString);
   CommitDsp();
}

void FaustConnector::UpdateDspFromIr()
{
   mDspDoubleBuf.GetBackBuffer().UpdateDspFromIr(mDspIr);
   CommitDsp();
}

void FaustConnector::CommitDsp()
{
   if (mDspDoubleBuf.GetBackBuffer().IsReady() == true)
   {
      // it's ready! do things with the new dsp while we still have it on the back buffer
      mDspUi.UpdateUserInterface(mDspDoubleBuf.GetBackBuffer());
      mDspIr = mDspDoubleBuf.GetBackBuffer().GetDspIr();
      mDspEditorBox->SetText(mDspIr.mDspString);
      // ship it to the audio thread
      mDspDoubleBuf.SwitchWhenReady();
   }
   else
   {
      HandleFaustError();
   }
}

void FaustConnector::HandleFaustError()
{
   if (mDspDoubleBuf.GetBackBuffer().HasError() == false)
      return;

   ofLog() << "Faust error:" << '\n'
           << mDspDoubleBuf.GetBackBuffer().GetErrorString();

   mEditMode = true;
   mDspEditorBox->SetError(true);
}

bool FaustConnector::IsEnabled() const
{
   return mEnabled;
}

void FaustConnector::SetEnabled(bool enabled)
{
   mEnabled = enabled;
}

void FaustConnector::DrawModule()
{
   if (Minimized() || IsVisible() == false)
      return;

   mDspUi.Impl_DrawControls();

   mUiEditCheckbox->Draw();

   // UI layout
   mWidth = MAX(mDspUi.GetUiWidth(), mUiControlsWidth) + mUiOriginX + mUiLayoutSpacing;
   mHeight = mDspUi.GetUiHeight() + mUiControlsHeight + mUiOriginY + mUiLayoutSpacing;

   mDspEditorBox->SetShowing(mEditMode);
   if (mEditMode)
   {
      mDspEditorBox->SetPosition(mUiOriginX, mHeight);

      ofRectangle rect = mDspEditorBox->GetRect(K(local));
      mWidth = MAX(mWidth, rect.x + rect.width + 3);
      mHeight = rect.y + rect.height + 3;

      mDspEditorBox->Draw();
   }
}

void FaustConnector::ExecuteCode()
{
   UpdateDspFromEditorBox();
}

void FaustConnector::CheckboxUpdated(Checkbox* checkbox, double time)
{
   mDspUi.Impl_CheckboxUpdate(checkbox, time);
}

void FaustConnector::TextEntryComplete(TextEntry* entry)
{
}

// TODO(Blake): what to do with time parameter?
void FaustConnector::Process(double time)
{
   PROFILER(FaustConnector);

   mDspDoubleBuf.BeginAudioThread();
   Impl_Process(time);
   mDspDoubleBuf.EndAudioThread();
}

inline void FaustConnector::Impl_Process(double time)
{
   // TODO(UI): when faust UI elements that act as visualizers are supported, we will need to treat them as valid outputs as well, and we shouldn't stop here if the dsp has any
   IAudioReceiver* target = GetTarget();
   if (target == nullptr)
      return;

   // TODO(Blake): decide if this is the best way to support the `enabled` button
   // IDEA: maybe we could do it with metadata attributes? (eg. have an attribute that says `disabledBehavior = bypass`)
   if (!mEnabled || !mDspDoubleBuf.GetFrontBuffer().IsReady())
   {
      // Make the "enabled" button act as a bypass for faust programs that look like audio effects
      if (mDspDoubleBuf.GetFrontBuffer().GetNumInputs() != 0 && GetBuffer()->NumActiveChannels() != 0)
      {
         SyncBuffers();
         for (int ch = 0; ch < GetBuffer()->NumActiveChannels(); ++ch)
         {
            Add(target->GetBuffer()->GetChannel(ch), GetBuffer()->GetChannel(ch), GetBuffer()->BufferSize());
            GetVizBuffer()->WriteChunk(GetBuffer()->GetChannel(ch), GetBuffer()->BufferSize(), ch);
         }
      }

      GetBuffer()->Reset();
      return;
   }

   { // setup faust buffers
      { // sync IO count
         int buf_count = MAX(mDspDoubleBuf.GetFrontBuffer().GetNumInputs(), mDspDoubleBuf.GetFrontBuffer().GetNumOutputs());
         SyncBuffers(buf_count);
      }

      { // input
         // enable to use the zero buffer for remaining mismatched channels
         int last_module_ch = MIN(FAUST_MAX_CHANNELS, GetBuffer()->NumActiveChannels());
         int last_dsp_ch = MIN(FAUST_MAX_CHANNELS, mDspDoubleBuf.GetFrontBuffer().GetNumInputs());
         for (int ch = 0; ch < last_dsp_ch; ++ch)
         {
            if (ch < last_module_ch)
               mInChannels[ch] = GetBuffer()->GetChannel(ch);
            else
               mInChannels[ch] = gZeroBuffer;
         }
      }

      { // output
         int last_ch = MIN(mDspDoubleBuf.GetFrontBuffer().GetNumOutputs(), MIN(FAUST_MAX_CHANNELS, target->GetBuffer()->NumActiveChannels()));

         gWorkChannelBuffer.SetNumActiveChannels(last_ch);

         for (int ch = 0; ch < last_ch; ++ch)
         {
            mOutChannels[ch] = gWorkChannelBuffer.GetChannel(ch);
         }

         {
            if (target->GetBuffer()->NumActiveChannels() != mDspDoubleBuf.GetFrontBuffer().GetNumOutputs())
               return;
         }
      }
   }

   mDspDoubleBuf.GetFrontBuffer().Process(time, mInChannels, mOutChannels);

   // copy to viz buffer
   for (int ch = 0; ch < gWorkChannelBuffer.NumActiveChannels(); ++ch)
   {
      Add(target->GetBuffer()->GetChannel(ch), gWorkChannelBuffer.GetChannel(ch), GetBuffer()->BufferSize());
      GetVizBuffer()->WriteChunk(gWorkChannelBuffer.GetChannel(ch), GetBuffer()->BufferSize(), ch);
   }

   GetBuffer()->Reset();
}
void FaustConnector::UpdateOldControlName(std::string& oldName)
{
   IDrawableModule::UpdateOldControlName(oldName);

   if (oldName == "__dsp_editor")
      oldName = "dsp editor";
}