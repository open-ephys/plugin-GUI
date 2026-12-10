#include "gtest/gtest.h"

#include <Processors/RecordNode/RecordEngine.h>
#include <TestFixtures.h>
#include <map>

namespace
{
class ParameterCapturingEngine : public RecordEngine
{
public:
    String getEngineId() const override { return "BINARY"; }
    void openFiles (File, int, int) override { valuesAtOpen = values; }
    void closeFiles() override {}
    void writeContinuousData (int, int, const float*, const double*, int) override {}
    void writeEvent (int, const EventPacket&) override {}
    void writeSpike (int, const Spike*) override {}
    void writeTimestampSyncText (uint64, int64, float, String) override {}

    void setParameter (EngineParameter& parameter) override
    {
        switch (parameter.type)
        {
            case EngineParameter::BOOL: values[parameter.id] = parameter.boolParam.value; break;
            case EngineParameter::INT: values[parameter.id] = parameter.intParam.value; break;
            case EngineParameter::FLOAT: values[parameter.id] = parameter.floatParam.value; break;
            case EngineParameter::STR: values[parameter.id] = parameter.strParam.value; break;
            case EngineParameter::MULTI: values[parameter.id] = parameter.multiParam.value; break;
        }
    }

    std::map<int, var> values;
    std::map<int, var> valuesAtOpen;
};

class RecordEngineOptionsTests : public testing::Test
{
protected:
    void SetUp() override
    {
        tester = std::make_unique<ProcessorTester> (
            TestSourceNodeBuilder (FakeSourceNodeParams { 2, 30000.0f, 1.0f }), ProcessorTesterMode::FullApp);
        auto* manager = binaryManager();
        ASSERT_NE (manager, nullptr);
        manager->addParameter (new EngineParameter (EngineParameter::INT, 7, "Integer", 2, -10, 10));
        manager->addParameter (new EngineParameter (EngineParameter::FLOAT, 11, "Float", 0.25, -1.0, 1.0));
        manager->addParameter (new EngineParameter (EngineParameter::STR, 19, "Identifier", "default"));
        manager->addParameter (new EngineParameter (EngineParameter::MULTI, 23, "Choice index", 0));
        node = tester->createProcessor<RecordNode> (Plugin::Processor::RECORD_NODE);
    }

    RecordEngineManager* binaryManager()
    {
        for (auto* manager : tester->controlPanel->getAvailableRecordEngines())
            if (manager->getID() == "BINARY")
                return manager;
        return nullptr;
    }

    Parameter* parameter (RecordNode& target, int id)
    {
        return target.getParameter (RecordNode::getEngineParameterName ("BINARY", id));
    }

    ParameterCapturingEngine* captureEngine (RecordNode& target)
    {
        auto capture = std::make_unique<ParameterCapturingEngine>();
        capture->registerManager (binaryManager());
        auto* result = capture.get();
        target.recordEngine = std::move (capture);
        target.recordThread->setEngine (target.recordEngine.get());
        return result;
    }

    std::unique_ptr<ProcessorTester> tester;
    RecordNode* node = nullptr;
};
}

TEST (RecordEngineParameters, FactoryRegistersManagerAndAppliesStandaloneDefaults)
{
    RecordEngineManager manager ("BINARY", "Parameter test", &engineFactory<ParameterCapturingEngine>);
    manager.addParameter (new EngineParameter (EngineParameter::BOOL, 0, "Boolean", true));
    std::unique_ptr<RecordEngine> engine (manager.instantiateEngine());
    ASSERT_NE (engine, nullptr);
    engine->configureEngine();
    auto* capture = dynamic_cast<ParameterCapturingEngine*> (engine.get());
    ASSERT_NE (capture, nullptr);
    ASSERT_EQ (capture->values.size(), 1);
    EXPECT_TRUE (bool (capture->values.at (0)));
}

TEST_F (RecordEngineOptionsTests, NodesApplyIndependentValuesBeforeOpeningFiles)
{
    XmlElement defaults ("ENGINE");
    binaryManager()->saveParametersToXml (&defaults);
    auto* second = tester->createProcessor<RecordNode> (Plugin::Processor::RECORD_NODE);
    parameter (*node, 0)->setNextValue (false, false);
    parameter (*node, 7)->setNextValue (-4, false);
    parameter (*node, 11)->setNextValue (0.75, false);
    parameter (*node, 19)->setNextValue ("node-one", false);
    parameter (*node, 23)->setNextValue (2, false);
    parameter (*second, 19)->setNextValue ("node-two", false);
    auto* firstEngine = captureEngine (*node);
    auto* secondEngine = captureEngine (*second);

    tester->startAcquisition (true, true);
    tester->stopAcquisition();
    ASSERT_EQ (firstEngine->valuesAtOpen.size(), binaryManager()->getNumParameters());
    ASSERT_EQ (secondEngine->valuesAtOpen.size(), binaryManager()->getNumParameters());
    EXPECT_FALSE (bool (firstEngine->valuesAtOpen.at (0)));
    EXPECT_EQ (int (firstEngine->valuesAtOpen.at (7)), -4);
    EXPECT_DOUBLE_EQ (double (firstEngine->valuesAtOpen.at (11)), 0.75);
    EXPECT_EQ (firstEngine->valuesAtOpen.at (19).toString(), "node-one");
    EXPECT_EQ (int (firstEngine->valuesAtOpen.at (23)), 2);
    EXPECT_TRUE (bool (secondEngine->valuesAtOpen.at (0)));
    EXPECT_EQ (secondEngine->valuesAtOpen.at (19).toString(), "node-two");
    XmlElement afterRecording ("ENGINE");
    binaryManager()->saveParametersToXml (&afterRecording);
    EXPECT_TRUE (defaults.isEquivalentTo (&afterRecording, false));
}

TEST_F (RecordEngineOptionsTests, ParameterValuesRoundTripWithNodeSettings)
{
    parameter (*node, 0)->setNextValue (false, false);
    parameter (*node, 7)->setNextValue (-4, false);
    parameter (*node, 11)->setNextValue (-0.75, false);
    parameter (*node, 19)->setNextValue ("identifier & metadata", false);
    parameter (*node, 23)->setNextValue (2, false);
    XmlElement saved ("PROCESSOR");
    node->saveToXml (&saved);

    auto* second = tester->createProcessor<RecordNode> (Plugin::Processor::RECORD_NODE);
    second->parametersAsXml = &saved;
    second->loadFromXml();
    second->parametersAsXml = nullptr;
    for (const int id : { 0, 7, 11, 19, 23 })
        EXPECT_EQ (parameter (*second, id)->getValue(), parameter (*node, id)->getValue()) << "Parameter " << id;
}
