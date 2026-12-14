/*
    ------------------------------------------------------------------

    This file is part of the Open Ephys GUI
    Copyright (C) 2024 Open Ephys

    ------------------------------------------------------------------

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

*/

#include "LfpDisplayNode.h"

#include <stdio.h>

#define MS_FROM_START Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - start) * 1000

using namespace LfpViewer;

LfpDisplayNode::LfpDisplayNode()
    : GenericProcessor ("LFP Viewer")
{
    for (int displayIndex = 0; displayIndex <= 3; displayIndex++)
    {
        triggerChannels.add (-1);
        latestTrigger.add (std::nullopt);
        latestCurrentTrigger.add (std::nullopt);
    }
}

AudioProcessorEditor* LfpDisplayNode::createEditor()
{
    editor = std::make_unique<LfpDisplayEditor> (this);
    return editor.get();
}

void LfpDisplayNode::initialize (bool signalChainIsLoading)
{
    if (! signalChainIsLoading && ! headlessMode)
    {
        LfpDisplayEditor* editor = (LfpDisplayEditor*) getEditor();
        editor->initialize (signalChainIsLoading);
    }
}

void LfpDisplayNode::updateSettings()
{
    LOGD ("Setting num inputs on LfpDisplayNode to ", getNumInputs());

    int64 start = Time::getHighResolutionTicks();

    for (auto displayBuffer : displayBuffers)
    {
        displayBuffer->prepareToUpdate();
    }

    for (int ch = 0; ch < getNumInputs(); ch++)
    {
        const ContinuousChannel* channel = continuousChannels[ch];

        uint16 streamId = channel->getStreamId();
        String name = channel->getStreamName();

        String stream_key = getDataStream (streamId)->getKey();

        if (displayBufferMap.count (streamId) == 0)
        {
            displayBuffers.add (new DisplayBuffer (streamId, name, channel->getSampleRate()));
            displayBufferMap[streamId] = displayBuffers.getLast();
        }
        else
        {
            displayBufferMap[streamId]->sampleRate = channel->getSampleRate();
            displayBufferMap[streamId]->name = name;
        }

        bool hasGroupMetadata = (! channel->group.name.equalsIgnoreCase ("default"));

        float ypos = channel->position.y;
        float xpos = channel->position.x;
        bool hasYposMetadata = false;
        bool hasXposMetadata = false;

        const int yposMetadataIndex = channel->findMetadata (MetadataDescriptor::MetadataType::FLOAT, 1, "channel.ypos");
        if (yposMetadataIndex >= 0)
        {
            if (const auto* yposValue = channel->getMetadataValue (yposMetadataIndex))
            {
                yposValue->getValue (ypos);
                hasYposMetadata = true;
                hasXposMetadata = true;
            }
        }

        displayBufferMap[streamId]->addChannel (channel->getName(), // name
                                                ch, // index
                                                channel->getChannelType(), // type
                                                channel->isRecorded,
                                                channel->group.number, // group
                                                xpos,
                                                ypos, // ypos
                                                channel->getDescription(),
                                                "None", // structure
                                                channel->inputRange.min, // inputRangeMin
                                                channel->inputRange.max, // inputRangeMax
                                                channel->getUnits(), // units
                                                hasGroupMetadata,
                                                hasYposMetadata,
                                                hasXposMetadata); // metadata flags
    }

    Array<DisplayBuffer*> toDelete;

    // Detect Neuropixels probes and store ADC count for each display buffer
    for (auto stream : getDataStreams())
    {
        uint16 streamId = stream->getStreamId();
        if (displayBufferMap.count (streamId) > 0)
        {
            int adcCount = 0;

            if (stream->device != nullptr)
            {
                int adcMetadataIndex = stream->device->findMetadata (
                    MetadataDescriptor::MetadataType::UINT16,
                    1,
                    "neuropixels.adcs");

                if (adcMetadataIndex > -1)
                {
                    const MetadataValue* value = stream->device->getMetadataValue (adcMetadataIndex);
                    uint16 numAdcs;
                    value->getValue (&numAdcs);
                    adcCount = int (numAdcs);
                }
            }

            displayBufferMap[streamId]->numAdcs = adcCount;
        }
    }

    for (auto displayBuffer : displayBuffers)
    {
        if (displayBuffer->isNeeded)
        {
            displayBuffer->update();
        }
        else
        {
            displayBufferMap.erase (displayBuffer->id);
            toDelete.add (displayBuffer);

            for (auto splitID : displayBuffer->displays)
            {
                LfpDisplayEditor* ed = (LfpDisplayEditor*) getEditor();
                ed->removeBufferForDisplay (splitID);
            }
        }
    }

    for (auto displayBuffer : toDelete)
    {
        displayBuffers.removeObject (displayBuffer, true);
    }

    LOGDD ("    Finished creating buffers in ", MS_FROM_START, " milliseconds");
}

void LfpDisplayNode::setSplitDisplays (Array<LfpDisplaySplitter*> splits)
{
    splitDisplays = splits;
}

uint16 LfpDisplayNode::getEventSourceId (const EventChannel* event)
{
    return event->getStreamId();
}

uint16 LfpDisplayNode::getChannelSourceId (const ChannelInfoObject* chan)
{
    return chan->getStreamId();
}

Array<DisplayBuffer*> LfpDisplayNode::getDisplayBuffers()
{
    Array<DisplayBuffer*> buffers;

    for (auto displayBuffer : displayBuffers)
    {
        if (displayBuffer->numChannels > 0)
            buffers.add (displayBuffer);
    }

    return buffers;
}

bool LfpDisplayNode::startAcquisition()
{
    if (! headlessMode)
    {
        LfpDisplayEditor* editor = (LfpDisplayEditor*) getEditor();
        editor->enable();
    }

    return true;
}

bool LfpDisplayNode::stopAcquisition()
{
    if (! headlessMode)
    {
        LfpDisplayEditor* editor = (LfpDisplayEditor*) getEditor();
        editor->disable();
    }

    for (auto split : splitDisplays)
    {
        Array<int> emptyArray = Array<int>();
        split->setFilteredChannels (emptyArray);
    }

    for (auto buffer : displayBuffers)
        buffer->ttlState = 0;

    return true;
}

void LfpDisplayNode::setParameter (int parameterIndex, float newValue)
{
    if (parameterIndex < 99)
    {
        triggerChannels.set (int (newValue), parameterIndex);
    }
    else
    {
        ContinuousChannel* chan = continuousChannels[int (newValue)];

        String msg = "AUDIO SELECT ";
        msg += String (chan->getStreamId()) + " ";
        msg += String (chan->getLocalIndex() + 1) + " ";

        broadcastMessage (msg);
    }
}

void LfpDisplayNode::startRecording()
{
    for (auto display : splitDisplays)
    {
        display->recordingStarted();
    }
}

void LfpDisplayNode::stopRecording()
{
    for (auto display : splitDisplays)
    {
        display->recordingStopped();
    }
}

void LfpDisplayNode::handleTTLEvent (TTLEventPtr event)
{
    const int eventId = event->getState() ? 1 : 0;
    const int eventChannel = event->getLine();
    const uint16 eventStreamId = event->getChannelInfo()->getStreamId();
    const int eventSourceNodeId = event->getChannelInfo()->getSourceNodeId();
    const int eventTime = int (event->getSampleNumber() - getFirstSampleNumberForBlock (eventStreamId));

    //LOGD("LFP Viewer received: ", eventSourceNodeId, " ", eventId, " ", event->getSampleNumber(), " ", getFirstSampleNumberForBlock(eventStreamId));

    if (eventId == 1)
    {
        for (int i = 0; i < 3; i++)

        {
            if (triggerChannels[i] == eventChannel)
            {
                if (splitDisplays[i]->selectedStreamId == eventStreamId)
                {
                    // if an event came in on the trigger channel
                    //std::cout << "Setting latest current trigger for stream " << eventStreamId << " to " << eventTime << std::endl;
                    latestCurrentTrigger.set (i, eventTime);
                }
            }
        }
    }

    if (displayBufferMap.count (eventStreamId))
    {
        displayBufferMap[eventStreamId]->addEvent (eventTime, eventChannel, eventId, getNumSamplesInBlock (eventStreamId));
    }

    const auto word = event->getWord();

    for (auto display : splitDisplays)
    {
        if (display->selectedStreamId == eventStreamId)
            display->options->setTTLWord (word);
    }
}

void LfpDisplayNode::initializeEventChannels()
{
    for (int i = 0; i < 3; i++)
        latestCurrentTrigger.set (i, std::nullopt); // reset

    for (auto displayBuffer : displayBuffers)
    {
        int numSamples = getNumSamplesInBlock (displayBuffer->id);
        displayBuffer->initializeEventChannel (numSamples);
    }
}

void LfpDisplayNode::finalizeEventChannels()
{
    for (int i = 0; i < 3; i++)
    {
        if (! latestTrigger[i].has_value() && latestCurrentTrigger[i].has_value()) // received a trigger, but not yet acknowledged
        {
            int triggerSample = int (*latestCurrentTrigger[i]) + splitDisplays[i]->displayBuffer->displayBufferIndices.getLast();
            //std::cout << "Setting latest trigger to " << triggerSample << std::endl;
            latestTrigger.set (i, triggerSample);
        }
    }

    for (auto displayBuffer : displayBuffers)
    {
        int numSamples = getNumSamplesInBlock (displayBuffer->id);
        displayBuffer->finalizeEventChannel (numSamples);
    }
}

void LfpDisplayNode::process (AudioBuffer<float>& buffer)
{
    initializeEventChannels();
    checkForEvents();
    finalizeEventChannels();
    auto isStreamDisplayed = [this] (uint16 streamId)
    {
        for (auto split : splitDisplays)
        {
            if (split != nullptr && split->isVisible() && split->selectedStreamId == streamId)
                return true;
        }

        return false;
    };

    for (int chan = 0; chan < buffer.getNumChannels(); ++chan)
    {
        const uint16 streamId = continuousChannels[chan]->getStreamId();
        if (! isStreamDisplayed (streamId))
            continue;

        auto displayBufferIt = displayBufferMap.find (streamId);
        if (displayBufferIt == displayBufferMap.end() || displayBufferIt->second == nullptr)
            continue;

        const uint32 nSamples = getNumSamplesInBlock (streamId);
        displayBufferIt->second->addData (buffer, chan, nSamples);
    }
}

std::optional<int64> LfpDisplayNode::getLatestTriggerTime (int id) const
{
    return latestTrigger[id];
}

void LfpDisplayNode::acknowledgeTrigger (int id)
{
    latestTrigger.set (id, std::nullopt);
}
