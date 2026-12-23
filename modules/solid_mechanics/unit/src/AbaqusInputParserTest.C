//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include <algorithm>
#include <sstream>
#include <string>

#include "AbaqusInputParser.h"
#include "AbaqusInputObjects.h"
#include "MooseUnitUtils.h"

using namespace Abaqus;

namespace
{

// Utility: find first child of a block by type string
template <typename NodeT>
NodeT *
findChild(Abaqus::BlockNode & node, const std::string & type)
{
  for (const auto & child : node._children)
    if (child && child->_type == type)
      return dynamic_cast<NodeT *>(child.get());
  return nullptr;
}

} // namespace

TEST(AbaqusInputParserTest, HeaderMapParsing)
{
  // Simulate a header line: "*Output, field, variable=PRESELECT, VALUE = 3"
  HeaderMap header({"*Output", "field", "variable=PRESELECT", "VALUE = 3"});

  // Presence-only key
  EXPECT_TRUE(header.has("field"));
  EXPECT_TRUE(header.get<bool>("field"));

  // Case-insensitive keys; values preserved (trimmed)
  EXPECT_TRUE(header.has("variable"));
  EXPECT_EQ(header.get<std::string>("variable"), "PRESELECT");

  EXPECT_TRUE(header.has("value"));
  EXPECT_EQ(header.get<int>("value"), 3);

  // Defaults and missing keys
  EXPECT_FALSE(header.has("missing"));
  EXPECT_EQ(header.get<int>("missing", 42), 42);
}

TEST(AbaqusInputParserTest, UnknownKeywordThrows)
{
  // Contains an unknown keyword *Foo that is neither a block nor an option
  std::istringstream in("*Heading\n** comment\n*Foo, bar=1\n");
  InputParser parser;
  try
  {
    parser.parse(in);
    FAIL() << "Expected an exception for unknown keyword";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("Unknown keyword '*Foo'"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, ContinuationEOFThrows)
{
  // Trailing comma must be followed by a continuation line
  std::istringstream in("*Heading\n*Node\n1, 0., 0.,");
  InputParser parser;
  try
  {
    parser.parse(in);
    FAIL() << "Expected an exception for missing continuation line";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("Expected a continuation line but got EOF"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, OptionDataAndContinuationJoin)
{
  // One option with two data lines; first ends with comma (continuation)
  std::istringstream in("*Boundary\n"
                        "XSYMM, 1, 1,\n"
                        "1.0\n"
                        "YSYMM, 2, 2\n");

  InputParser parser;
  parser.parse(in);

  // Root should have a single option child of type "boundary"
  ASSERT_EQ(parser._children.size(), 1u);
  auto * opt = dynamic_cast<OptionNode *>(parser._children[0].get());
  ASSERT_NE(opt, nullptr);
  EXPECT_EQ(opt->_type, "boundary");

  // Data lines are tokenized and trimmed; continuation was joined before tokenization
  ASSERT_EQ(opt->_data.size(), 2u);
  // First logical line contains the full continued data (",\n 1.0" joined)
  ASSERT_GE(opt->_data[0].size(), 4u);
  EXPECT_EQ(opt->_data[0][0], "XSYMM");
  EXPECT_EQ(opt->_data[0][1], "1");
  EXPECT_EQ(opt->_data[0][2], "1");
  EXPECT_EQ(opt->_data[0][3], "1.0");

  // Second data row
  ASSERT_GE(opt->_data[1].size(), 3u);
  EXPECT_EQ(opt->_data[1][0], "YSYMM");
  EXPECT_EQ(opt->_data[1][1], "2");
  EXPECT_EQ(opt->_data[1][2], "2");
}

TEST(AbaqusInputParserTest, OptionDataMultipleLines)
{
  // Two separate data lines under a single option (no continuation)
  std::istringstream in("*Boundary\n"
                        "XSYMM, 1, 1, 1.0\n"
                        "YSYMM, 2, 3, -2.5\n");

  InputParser parser;
  parser.parse(in);

  ASSERT_EQ(parser._children.size(), 1u);
  auto * opt = dynamic_cast<OptionNode *>(parser._children[0].get());
  ASSERT_NE(opt, nullptr);
  EXPECT_EQ(opt->_type, "boundary");

  ASSERT_EQ(opt->_data.size(), 2u);
  // First row
  ASSERT_GE(opt->_data[0].size(), 4u);
  EXPECT_EQ(opt->_data[0][0], "XSYMM");
  EXPECT_EQ(opt->_data[0][1], "1");
  EXPECT_EQ(opt->_data[0][2], "1");
  EXPECT_EQ(opt->_data[0][3], "1.0");
  // Second row
  ASSERT_GE(opt->_data[1].size(), 4u);
  EXPECT_EQ(opt->_data[1][0], "YSYMM");
  EXPECT_EQ(opt->_data[1][1], "2");
  EXPECT_EQ(opt->_data[1][2], "3");
  EXPECT_EQ(opt->_data[1][3], "-2.5");
}

TEST(AbaqusInputParserTest, NsetMultipleLines)
{
  // Two data lines under an Nset option inside an Assembly block
  std::istringstream in("*Assembly, name=A\n"
                        "*Nset, nset=ALL, instance=I\n"
                        "1, 2\n"
                        "3, 4\n"
                        "*End Assembly\n");

  InputParser parser;
  parser.parse(in);

  auto * asmb = findChild<BlockNode>(parser, "assembly");
  ASSERT_NE(asmb, nullptr);
  auto * nset = findChild<OptionNode>(*asmb, "nset");
  ASSERT_NE(nset, nullptr);

  EXPECT_TRUE(nset->_header.has("nset"));
  EXPECT_EQ(nset->_header.get<std::string>("nset"), "ALL");
  EXPECT_TRUE(nset->_header.has("instance"));
  EXPECT_EQ(nset->_header.get<std::string>("instance"), "I");

  ASSERT_EQ(nset->_data.size(), 2u);
  ASSERT_EQ(nset->_data[0].size(), 2u);
  ASSERT_EQ(nset->_data[1].size(), 2u);
  EXPECT_EQ(nset->_data[0][0], "1");
  EXPECT_EQ(nset->_data[0][1], "2");
  EXPECT_EQ(nset->_data[1][0], "3");
  EXPECT_EQ(nset->_data[1][1], "4");
}

TEST(AbaqusInputParserTest, NsetContinuationAndMultipleLines)
{
  // First logical row uses a continuation to span two physical lines
  std::istringstream in("*Assembly, name=A\n"
                        "*Nset, nset=A, instance=I\n"
                        "1, 2,\n"
                        "3, 4\n"
                        "5, 6\n"
                        "*End Assembly\n");

  InputParser parser;
  parser.parse(in);

  auto * asmb = findChild<BlockNode>(parser, "assembly");
  ASSERT_NE(asmb, nullptr);
  auto * nset = findChild<OptionNode>(*asmb, "nset");
  ASSERT_NE(nset, nullptr);

  EXPECT_EQ(nset->_header.get<std::string>("nset"), "A");
  EXPECT_EQ(nset->_header.get<std::string>("instance"), "I");

  // After continuation joining, expect two logical data rows: [1,2,3,4] and [5,6]
  ASSERT_EQ(nset->_data.size(), 2u);
  ASSERT_EQ(nset->_data[0].size(), 4u);
  EXPECT_EQ(nset->_data[0][0], "1");
  EXPECT_EQ(nset->_data[0][1], "2");
  EXPECT_EQ(nset->_data[0][2], "3");
  EXPECT_EQ(nset->_data[0][3], "4");

  ASSERT_EQ(nset->_data[1].size(), 2u);
  EXPECT_EQ(nset->_data[1][0], "5");
  EXPECT_EQ(nset->_data[1][1], "6");
}

TEST(AbaqusInputParserTest, SquareInpTreeAndAssembly)
{
  // Minimal assembly-style content to avoid external data dependency
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n1, 0., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=1, Variables=1\n"
                        "1\n"
                        "*Element, Type=U1, Elset=CUBE\n"
                        "1, 1\n"
                        "*UEL PROPERTY, elset=CUBE\n"
                        "1.0\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        "*Nset, nset=ALL, instance=Cube-1\n"
                        "1\n"
                        "*End Assembly\n");

  InputParser parser;

  parser.parse(in);

  EXPECT_FALSE(parser.isFlat());

  auto * part = findChild<BlockNode>(parser, "part");
  auto * asmb = findChild<BlockNode>(parser, "assembly");
  ASSERT_NE(part, nullptr);
  ASSERT_NE(asmb, nullptr);

  EXPECT_NE(findChild<OptionNode>(*part, "node"), nullptr);
  EXPECT_NE(findChild<OptionNode>(*part, "user element"), nullptr);
  EXPECT_NE(findChild<OptionNode>(*part, "element"), nullptr);
  EXPECT_NE(findChild<OptionNode>(*part, "uel property"), nullptr);

  auto * inst = findChild<BlockNode>(*asmb, "instance");
  ASSERT_NE(inst, nullptr);

  auto * nset_any = findChild<OptionNode>(*asmb, "nset");
  ASSERT_NE(nset_any, nullptr);
  EXPECT_TRUE(nset_any->_header.has("nset"));
  EXPECT_TRUE(nset_any->_header.has("instance"));
}

TEST(AbaqusInputParserTest, FlatFileDetection)
{
  // Minimal flat-style file without an Assembly block
  std::istringstream in("*Part, name=P\n"
                        "*Node\n1, 0., 0.\n"
                        "*End Part\n"
                        "*Step\n*Static\n1., 1.\n*End Step\n");

  InputParser parser;
  parser.parse(in);

  EXPECT_TRUE(parser.isFlat());
  // Has Part and Step blocks
  EXPECT_NE(findChild<BlockNode>(parser, "part"), nullptr);
  EXPECT_NE(findChild<BlockNode>(parser, "step"), nullptr);
}

TEST(AbaqusInputParserTest, AssemblyScopedSetsAndIndices)
{
  // Build a minimal assembly with an instance and both header- and inline-scoped sets
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=1, Variables=1\n"
                        "1\n"
                        "*Element, Type=U1, Elset=CUBE\n"
                        "1, 1\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        // Header-scoped set using clean integers
                        "*Nset, nset=ALL, instance=Cube-1\n"
                        "1, 2\n"
                        // Inline instance-qualified set
                        "*Nset, nset=INLINE\n"
                        "Cube-1.1, Cube-1.2\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  ASSERT_TRUE(model._assembly);
  ASSERT_TRUE(model._assembly->_instance.has("Cube-1"));
  const auto & inst = model.getInstance("Cube-1");

  // Node index resolution: inline vs instance parameter
  const auto idx_inline = model.getNodeIndex("Cube-1.2");
  const auto idx_scoped = model.getNodeIndex("2", &inst);
  EXPECT_EQ(idx_inline, idx_scoped);

  // Element index resolution mirrors node logic
  const auto eidx_inline = model.getElementIndex("Cube-1.1");
  const auto eidx_scoped = model.getElementIndex("1", &inst);
  EXPECT_EQ(eidx_inline, eidx_scoped);

  // Header-scoped set populated
  ASSERT_TRUE(model._nsets.find("ALL") != model._nsets.end());
  const auto & all = model._nsets.at("ALL");
  ASSERT_EQ(all.size(), 2u);
  EXPECT_NE(std::find(all.begin(), all.end(), model.getNodeIndex("1", &inst)), all.end());
  EXPECT_NE(std::find(all.begin(), all.end(), model.getNodeIndex("2", &inst)), all.end());

  // Inline-scoped set populated
  ASSERT_TRUE(model._nsets.find("INLINE") != model._nsets.end());
  const auto & inline_set = model._nsets.at("INLINE");
  ASSERT_EQ(inline_set.size(), 2u);
  EXPECT_NE(std::find(inline_set.begin(), inline_set.end(), model.getNodeIndex("Cube-1.1")),
            inline_set.end());
  EXPECT_NE(std::find(inline_set.begin(), inline_set.end(), model.getNodeIndex("Cube-1.2")),
            inline_set.end());
}

TEST(AbaqusInputParserTest, AssemblyScopedSetsAmbiguityError)
{
  // Both header instance= and inline instance-qualified tokens -> ambiguous
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        "*Nset, nset=BAD, instance=Cube-1\n"
                        "Cube-1.1\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  try
  {
    model.parse(parser);
    FAIL() << "Expected ambiguous instance scoping error";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("Ambiguous set token"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, AssemblyElsetToNsetCopyWithInstance)
{
  // Element set in part, assembly-level nodeset created from elset with instance scoping
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=CUBE\n"
                        "1, 1, 2\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        // Create a nodeset from the element set, assembly-level with instance
                        "*Nset, nset=NODES_FROM_E, elset=CUBE, instance=Cube-1\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  ASSERT_TRUE(model._nsets.find("NODES_FROM_E") != model._nsets.end());
  const auto & ns = model._nsets.at("NODES_FROM_E");
  ASSERT_EQ(ns.size(), 2u);

  const auto & inst = model.getInstance("Cube-1");
  const auto n1 = model.getNodeIndex("1", &inst);
  const auto n2 = model.getNodeIndex("2", &inst);
  EXPECT_NE(std::find(ns.begin(), ns.end(), n1), ns.end());
  EXPECT_NE(std::find(ns.begin(), ns.end(), n2), ns.end());
}

TEST(AbaqusInputParserTest, AssemblyNsetRequiresInstance)
{
  // Assembly-level nodeset must specify an instance (header or inline). Numeric-only should error.
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        "*Nset, nset=BAD\n"
                        "1, 2\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  try
  {
    model.parse(parser);
    FAIL() << "Expected error due to missing instance for assembly-level *Nset";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("requires an instance"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, MultipleInstances_AssemblyLevelSets)
{
  // Two instances of the same part; create assembly-level sets mixing nodes from both
  std::istringstream in("*Part, name=P\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        "*End Part\n"
                        "*Assembly, name=A\n"
                        "*Instance, name=I1, part=P\n"
                        "*End Instance\n"
                        "*Instance, name=I2, part=P\n"
                        "*End Instance\n"
                        // Header-scoped nodeset for I1
                        "*Nset, nset=NS_I1, instance=I1\n"
                        "1, 2\n"
                        // Mixed inline instance-qualified nodeset
                        "*Nset, nset=NS_MIXED\n"
                        "I1.1, I2.2\n"
                        // Assembly-level elset for I2 via inline instance-qualified element id
                        "*Elset, elset=ES_I2\n"
                        "I2.1\n"
                        // Create nodeset from elset at assembly scope for I2
                        "*Nset, nset=NS_FROM_ES, elset=EALL, instance=I2\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  // Instances exist
  const auto & i1 = model.getInstance("I1");
  const auto & i2 = model.getInstance("I2");

  // Header-scoped nodeset indices resolve within I1
  ASSERT_TRUE(model._nsets.find("NS_I1") != model._nsets.end());
  const auto & ns_i1 = model._nsets.at("NS_I1");
  ASSERT_EQ(ns_i1.size(), 2u);
  EXPECT_NE(std::find(ns_i1.begin(), ns_i1.end(), model.getNodeIndex("1", &i1)), ns_i1.end());
  EXPECT_NE(std::find(ns_i1.begin(), ns_i1.end(), model.getNodeIndex("2", &i1)), ns_i1.end());

  // Mixed inline nodeset contains nodes from different instances
  ASSERT_TRUE(model._nsets.find("NS_MIXED") != model._nsets.end());
  const auto & ns_mixed = model._nsets.at("NS_MIXED");
  ASSERT_EQ(ns_mixed.size(), 2u);
  EXPECT_NE(std::find(ns_mixed.begin(), ns_mixed.end(), model.getNodeIndex("I1.1")),
            ns_mixed.end());
  EXPECT_NE(std::find(ns_mixed.begin(), ns_mixed.end(), model.getNodeIndex("I2.2")),
            ns_mixed.end());

  // Assembly-level elset for I2 and derived nodeset from that elset
  ASSERT_TRUE(model._elsets.find("ES_I2") != model._elsets.end());
  const auto & es_i2 = model._elsets.at("ES_I2");
  ASSERT_EQ(es_i2.size(), 1u);
  EXPECT_NE(std::find(es_i2.begin(), es_i2.end(), model.getElementIndex("1", &i2)), es_i2.end());

  ASSERT_TRUE(model._nsets.find("NS_FROM_ES") != model._nsets.end());
  const auto & ns_from_es = model._nsets.at("NS_FROM_ES");
  ASSERT_EQ(ns_from_es.size(), 2u);
  EXPECT_NE(std::find(ns_from_es.begin(), ns_from_es.end(), model.getNodeIndex("1", &i2)),
            ns_from_es.end());
  EXPECT_NE(std::find(ns_from_es.begin(), ns_from_es.end(), model.getNodeIndex("2", &i2)),
            ns_from_es.end());
}

TEST(AbaqusInputParserTest, MultipleInstances_PartLevelSetsMerged)
{
  // Part-level sets should merge across instances into model-level sets with proper offsets
  std::istringstream in("*Part, name=P\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        // Define part-level sets
                        "*Nset, nset=PN\n"
                        "1, 2\n"
                        // Define a part-level elset by referencing an existing one
                        "*Elset, elset=PE\n"
                        "EALL\n"
                        "*End Part\n"
                        "*Assembly, name=A\n"
                        "*Instance, name=I1, part=P\n"
                        "*End Instance\n"
                        "*Instance, name=I2, part=P\n"
                        "*End Instance\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  const auto & i1 = model.getInstance("I1");
  const auto & i2 = model.getInstance("I2");

  // Part-level nodeset PN should contain nodes from both instances
  ASSERT_TRUE(model._nsets.find("PN") != model._nsets.end());
  const auto & pn = model._nsets.at("PN");
  ASSERT_EQ(pn.size(), 4u);
  EXPECT_NE(std::find(pn.begin(), pn.end(), model.getNodeIndex("1", &i1)), pn.end());
  EXPECT_NE(std::find(pn.begin(), pn.end(), model.getNodeIndex("2", &i1)), pn.end());
  EXPECT_NE(std::find(pn.begin(), pn.end(), model.getNodeIndex("1", &i2)), pn.end());
  EXPECT_NE(std::find(pn.begin(), pn.end(), model.getNodeIndex("2", &i2)), pn.end());

  // Part-level elset PE should contain elements from both instances
  ASSERT_TRUE(model._elsets.find("PE") != model._elsets.end());
  const auto & pe = model._elsets.at("PE");
  ASSERT_EQ(pe.size(), 2u);
  EXPECT_NE(std::find(pe.begin(), pe.end(), model.getElementIndex("1", &i1)), pe.end());
  EXPECT_NE(std::find(pe.begin(), pe.end(), model.getElementIndex("1", &i2)), pe.end());
}

TEST(AbaqusInputParserTest, MultipleInstances_PartLevelElsetNumericMerged)
{
  // Part-level elset defined numerically should merge across instances
  std::istringstream in(
      "*Part, name=P\n"
      "*Node\n"
      "1, 0., 0.\n"
      "2, 1., 0.\n"
      "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
      "1, 2\n"
      "*Element, Type=U1, Elset=EALL\n"
      "1, 1, 2\n"
      // Define part-level elset numerically (using GENERATE to ensure robust parsing)
      "*Elset, elset=PE, generate\n"
      "1, 1, 1\n"
      "*End Part\n"
      "*Assembly, name=A\n"
      "*Instance, name=I1, part=P\n"
      "*End Instance\n"
      "*Instance, name=I2, part=P\n"
      "*End Instance\n"
      "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  const auto & i1 = model.getInstance("I1");
  const auto & i2 = model.getInstance("I2");

  // Part-level elset exists and contains the single element index
  ASSERT_TRUE(model._part.has("P"));
  const auto & part = model._part["P"];
  ASSERT_FALSE(part._element_id_to_index.empty());
  ASSERT_TRUE(part._element_id_to_index.find(1) != part._element_id_to_index.end());
  ASSERT_TRUE(part._elsets.find("EALL") != part._elsets.end());
  const auto & eall_part = part._elsets.at("EALL");
  ASSERT_EQ(eall_part.size(), 1u);
  ASSERT_TRUE(part._elsets.find("PE") != part._elsets.end());
  const auto & pe_part = part._elsets.at("PE");
  ASSERT_EQ(pe_part.size(), 1u);

  ASSERT_TRUE(model._elsets.find("PE") != model._elsets.end());
  const auto & pe = model._elsets.at("PE");
  ASSERT_EQ(pe.size(), 2u);
  EXPECT_NE(std::find(pe.begin(), pe.end(), model.getElementIndex("1", &i1)), pe.end());
  EXPECT_NE(std::find(pe.begin(), pe.end(), model.getElementIndex("1", &i2)), pe.end());
}

// A part-level *Elset with a bare numeric data line (no GENERATE) populates the set.
TEST(AbaqusInputParserTest, PartLevelElsetNumericBareLine)
{
  std::istringstream in("*Part, name=P\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        // Bare numeric element set definition (no GENERATE)
                        "*Elset, elset=PE\n"
                        "1\n"
                        "*End Part\n"
                        "*Assembly, name=A\n"
                        "*Instance, name=I1, part=P\n"
                        "*End Instance\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  ASSERT_TRUE(model._part.has("P"));
  const auto & part = model._part["P"];

  // EXPECTED: PE should contain element id 1 resolved to the part-local index.
  ASSERT_TRUE(part._elsets.find("PE") != part._elsets.end());
  const auto & pe_part = part._elsets.at("PE");
  ASSERT_EQ(pe_part.size(), 1u);
}

TEST(AbaqusInputParserTest, BoundaryInstanceScopedSingleNode)
{
  // Boundary with instance-scoped single node should resolve clean integer within that instance
  std::istringstream in("*Part, name=Cube\n"
                        "*Node\n"
                        "1, 0., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=1, Variables=1\n"
                        "1\n"
                        "*Element, Type=U1, Elset=CUBE\n"
                        "1, 1\n"
                        "*End Part\n"
                        "*Assembly, name=Assembly\n"
                        "*Instance, name=Cube-1, part=Cube\n"
                        "*End Instance\n"
                        "*End Assembly\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*Boundary, instance=Cube-1\n"
                        "1, 1, 1, 7.5\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::AssemblyModel model;
  model.parse(parser);

  ASSERT_EQ(model._step.size(), 1u);
  const auto & step = model._step[0];
  const auto & inst = model.getInstance("Cube-1");
  const auto idx = model.getNodeIndex("1", &inst);

  // DOF id = 1 should have value 7.5 at the resolved node index
  ASSERT_TRUE(step._bc_var_node_value_map.find(1) != step._bc_var_node_value_map.end());
  const auto & node_value = step._bc_var_node_value_map.at(1);
  ASSERT_TRUE(node_value.find(idx) != node_value.end());
  EXPECT_DOUBLE_EQ(node_value.at(idx), 7.5);
}

TEST(AbaqusInputParserTest, AmplitudeAndFieldParsing)
{
  // *Amplitude table (one pair split across a continuation line) plus two *Field assignments in
  // a step: one pointing at the amplitude (single node), one plain ramp (nodeset). A second, empty
  // step checks that both *Field assignments persist unless reassigned.
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*Nset, nset=ALL\n"
                        "1, 2\n"
                        "*Amplitude, name=AMP1\n"
                        "0.0, 0.0, 0.5,\n"
                        "10.0\n"
                        "1.0, 20.0\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*Field, Variable=1, Amplitude=AMP1\n"
                        "1, 2.0\n"
                        "*Field, Variable=2\n"
                        "ALL, 5.0\n"
                        "*End Step\n"
                        "*Step, name=S2\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);
  EXPECT_TRUE(parser.isFlat());

  Abaqus::FlatModel model;
  model.parse(parser);

  // Amplitude table: pairs joined despite being split across lines
  ASSERT_TRUE(model._amplitudes.find("AMP1") != model._amplitudes.end());
  const auto & amp = model._amplitudes.at("AMP1");
  ASSERT_EQ(amp._time.size(), 3u);
  EXPECT_DOUBLE_EQ(amp._time[0], 0.0);
  EXPECT_DOUBLE_EQ(amp._value[0], 0.0);
  EXPECT_DOUBLE_EQ(amp._time[1], 0.5);
  EXPECT_DOUBLE_EQ(amp._value[1], 10.0);
  EXPECT_DOUBLE_EQ(amp._time[2], 1.0);
  EXPECT_DOUBLE_EQ(amp._value[2], 20.0);

  ASSERT_EQ(model._step.size(), 2u);
  const auto & step1 = model._step[0];
  const auto idx1 = model.getNodeIndex("1");
  const auto idx2 = model.getNodeIndex("2");

  // Field variable 1: amplitude-scaled assignment on a single node
  ASSERT_TRUE(step1._field_var_node_value_map.find(1) != step1._field_var_node_value_map.end());
  const auto & field1 = step1._field_var_node_value_map.at(1);
  ASSERT_TRUE(field1.find(idx1) != field1.end());
  EXPECT_DOUBLE_EQ(field1.at(idx1)._value, 2.0);
  EXPECT_EQ(field1.at(idx1)._amplitude, "AMP1");

  // Field variable 2: plain ramp assignment via a nodeset (no amplitude)
  ASSERT_TRUE(step1._field_var_node_value_map.find(2) != step1._field_var_node_value_map.end());
  const auto & field2 = step1._field_var_node_value_map.at(2);
  ASSERT_TRUE(field2.find(idx1) != field2.end());
  ASSERT_TRUE(field2.find(idx2) != field2.end());
  EXPECT_DOUBLE_EQ(field2.at(idx1)._value, 5.0);
  EXPECT_TRUE(field2.at(idx1)._amplitude.empty());

  // Step 2 does not re-specify *Field: both assignments persist unchanged
  const auto & step2 = model._step[1];
  ASSERT_TRUE(step2._field_var_node_value_map.find(1) != step2._field_var_node_value_map.end());
  EXPECT_DOUBLE_EQ(step2._field_var_node_value_map.at(1).at(idx1)._value, 2.0);
  EXPECT_EQ(step2._field_var_node_value_map.at(1).at(idx1)._amplitude, "AMP1");
  ASSERT_TRUE(step2._field_var_node_value_map.find(2) != step2._field_var_node_value_map.end());
  EXPECT_DOUBLE_EQ(step2._field_var_node_value_map.at(2).at(idx1)._value, 5.0);
}

TEST(AbaqusInputParserTest, FieldUndefinedAmplitudeErrors)
{
  // *Field referencing an amplitude table that was never defined should error at parse time
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*Field, Variable=1, Amplitude=MISSING\n"
                        "1, 2.0\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  try
  {
    model.parse(parser);
    FAIL() << "Expected error for undefined amplitude reference";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("is not defined"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, DuplicateAmplitudeNameErrors)
{
  std::istringstream in("*Amplitude, name=AMP1\n"
                        "0.0, 0.0, 1.0, 1.0\n"
                        "*Amplitude, name=AMP1\n"
                        "0.0, 0.0, 1.0, 1.0\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  try
  {
    model.parse(parser);
    FAIL() << "Expected error for duplicate amplitude name";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("Duplicate *Amplitude name"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, AmplitudeStepTimeUnsupported)
{
  // Only TIME=TOTAL TIME (the default) is currently supported
  std::istringstream in("*Amplitude, name=AMP1, time=STEP TIME\n"
                        "0.0, 0.0, 1.0, 1.0\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  try
  {
    model.parse(parser);
    FAIL() << "Expected error for TIME=STEP TIME";
  }
  catch (const std::exception & e)
  {
    std::string msg(e.what());
    ASSERT_NE(msg.find("TIME=TOTAL TIME"), std::string::npos) << msg;
  }
}

TEST(AbaqusInputParserTest, InstanceTranslationAndRotation)
{
  // I1 is translated only. I2 is translated by (0,1,0), then rotated by 90 degrees about the axis
  // through a=(1,0,0) and b=(1,0,1), i.e. a z-parallel axis that does not pass through the origin.
  std::istringstream in("*Part, name=P\n"
                        "*Node\n"
                        "1, 0., 0., 0.\n"
                        "2, 1., 0., 0.\n"
                        "3, 2., 0., 0.\n"
                        "*End Part\n"
                        "*Assembly, name=A\n"
                        "*Instance, name=I1, part=P\n"
                        "10., 0., 0.\n"
                        "*End Instance\n"
                        "*Instance, name=I2, part=P\n"
                        "0., 1., 0.\n"
                        "1., 0., 0., 1., 0., 1., 90.\n"
                        "*End Instance\n"
                        "*End Assembly\n");

  Abaqus::InputParser parser;
  parser.parse(in);
  EXPECT_FALSE(parser.isFlat());

  Abaqus::AssemblyModel model;
  model.parse(parser);

  const auto & i1 = model.getInstance("I1");
  const auto & i2 = model.getInstance("I2");

  // I1: p + (10,0,0)
  const Real gold_i1[3][3] = {{10., 0., 0.}, {11., 0., 0.}, {12., 0., 0.}};

  // I2: q = p + (0,1,0) - a, rotated by +90 degrees about +z (right-hand rule, (x,y) -> (-y,x)),
  // then shifted back by a:
  //   (0,0,0) -> q=(-1,1,0) -> (-1,-1,0) -> (0,-1,0)
  //   (1,0,0) -> q=( 0,1,0) -> (-1, 0,0) -> (0, 0,0)
  //   (2,0,0) -> q=( 1,1,0) -> (-1, 1,0) -> (0, 1,0)
  const Real gold_i2[3][3] = {{0., -1., 0.}, {0., 0., 0.}, {0., 1., 0.}};

  for (const auto n : make_range(3))
  {
    const auto id = std::to_string(n + 1);
    const auto & p1 = model._nodes[model.getNodeIndex(id, &i1)]._point;
    const auto & p2 = model._nodes[model.getNodeIndex(id, &i2)]._point;
    for (const auto d : make_range(3))
    {
      EXPECT_NEAR(p1(d), gold_i1[n][d], 1e-12) << "I1 node " << id << " component " << d;
      EXPECT_NEAR(p2(d), gold_i2[n][d], 1e-12) << "I2 node " << id << " component " << d;
    }
  }
}

TEST(AbaqusInputParserTest, EmptyPositionalFields)
{
  // An empty field in a positional data line takes the Abaqus default for that position:
  // *Boundary "N1, 1,, 0.5": the last DOF defaults to the first DOF.
  // *Static ", 2.0": the initial increment defaults to the step time period.
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*Nset, nset=N1\n"
                        "1, 2\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        ", 2.0\n"
                        "*Boundary\n"
                        "N1, 1,, 0.5\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  // the empty field is kept, so later fields stay in position
  auto * step_block = findChild<Abaqus::BlockNode>(parser, "step");
  ASSERT_NE(step_block, nullptr);
  auto * boundary = findChild<Abaqus::OptionNode>(*step_block, "boundary");
  ASSERT_NE(boundary, nullptr);
  ASSERT_EQ(boundary->_data.size(), 1u);
  ASSERT_EQ(boundary->_data[0].size(), 4u);
  EXPECT_TRUE(boundary->_data[0][2].empty());

  Abaqus::FlatModel model;
  model.parse(parser);

  ASSERT_EQ(model._step.size(), 1u);
  const auto & step = model._step[0];

  // *Static defaults
  EXPECT_DOUBLE_EQ(step._duration, 2.0);
  EXPECT_DOUBLE_EQ(step._dt, 2.0);
  EXPECT_DOUBLE_EQ(step._dt_min, 1e-5 * 2.0);
  EXPECT_EQ(step._dt_max, std::numeric_limits<Real>::max());

  // only DOF 1 is constrained, with value 0.5 on both nodes of N1
  const auto & bcs = step._bc_var_node_value_map;
  ASSERT_EQ(bcs.size(), 1u);
  ASSERT_TRUE(bcs.find(1) != bcs.end());
  const auto & node_value = bcs.at(1);
  ASSERT_EQ(node_value.size(), 2u);
  EXPECT_DOUBLE_EQ(node_value.at(model.getNodeIndex("1")), 0.5);
  EXPECT_DOUBLE_EQ(node_value.at(model.getNodeIndex("2")), 0.5);
}

TEST(AbaqusInputParserTest, EmptyListFields)
{
  // An empty field before the last value of a list-valued data line is zero, so the values after
  // it keep their positions. An empty field after the last value of a line adds no value.
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1, Properties=4\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        "*Uel Property, elset=EALL\n"
                        "1.0, , 3.0, \n"
                        "4.0\n"
                        "*Amplitude, name=AMP1\n"
                        "0.0, , 1.0, 2.0\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  model.parse(parser);

  ASSERT_EQ(model._properties.size(), 1u);
  const auto & props = model._properties.front().first;
  ASSERT_EQ(props.size(), 4u);
  EXPECT_DOUBLE_EQ(props[0], 1.0);
  EXPECT_DOUBLE_EQ(props[1], 0.0);
  EXPECT_DOUBLE_EQ(props[2], 3.0);
  EXPECT_DOUBLE_EQ(props[3], 4.0);

  const auto & amp = libmesh_map_find(model._amplitudes, "AMP1");
  ASSERT_EQ(amp._time.size(), 2u);
  EXPECT_DOUBLE_EQ(amp._time[0], 0.0);
  EXPECT_DOUBLE_EQ(amp._value[0], 0.0);
  EXPECT_DOUBLE_EQ(amp._time[1], 1.0);
  EXPECT_DOUBLE_EQ(amp._value[1], 2.0);
}

TEST(AbaqusInputParserTest, EmptyElementNodeNumberErrors)
{
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, , 2\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  EXPECT_MOOSEERROR_MSG_CONTAINS(model.parse(parser), "Empty element or node number");
}

TEST(AbaqusInputParserTest, CarriageReturnLineEndings)
{
  // a line ending of CR LF must not hide the comma that continues a line
  std::istringstream in("*Node\r\n"
                        "1, 0.,\r\n"
                        "0.\r\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  auto * node = findChild<Abaqus::OptionNode>(parser, "node");
  ASSERT_NE(node, nullptr);
  ASSERT_EQ(node->_data.size(), 1u);
  ASSERT_EQ(node->_data[0].size(), 3u);
  EXPECT_EQ(node->_data[0][2], "0.");
}

TEST(AbaqusInputParserTest, CommentEndingWithComma)
{
  // a comment line is not continued, also when it ends with a comma
  std::istringstream in("*Node\n"
                        "** nodes 1, 2,\n"
                        "1, 0., 0.\n"
                        "*Nset, nset=N1\n"
                        "1\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  auto * node = findChild<Abaqus::OptionNode>(parser, "node");
  ASSERT_NE(node, nullptr);
  EXPECT_EQ(node->_data.size(), 1u);
  EXPECT_NE(findChild<Abaqus::OptionNode>(parser, "nset"), nullptr);
}

TEST(AbaqusInputParserTest, MissingEndThrows)
{
  std::istringstream in("*Part, name=P\n"
                        "*Node\n"
                        "1, 0., 0.\n");

  Abaqus::InputParser parser;
  EXPECT_MOOSEERROR_MSG_CONTAINS(parser.parse(in), "Missing '*End part'");
}

TEST(AbaqusInputParserTest, UnexpectedEndThrows)
{
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "*End Part\n");

  Abaqus::InputParser parser;
  EXPECT_MOOSEERROR_MSG_CONTAINS(parser.parse(in), "Unexpected '*End Part'");
}

TEST(AbaqusInputParserTest, UELPropertyCountErrors)
{
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1, Properties=4\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        "*Uel Property, elset=EALL\n"
                        "1.0, 2.0\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  EXPECT_MOOSEERROR_MSG_CONTAINS(model.parse(parser), "*UEL Property supplies 2 values");
}

TEST(AbaqusInputParserTest, UserElementTypeIgnoresCase)
{
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=u1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  model.parse(parser);
  EXPECT_EQ(model._elements.size(), 1u);
}

TEST(AbaqusInputParserTest, InvalidDLoadTypeErrors)
{
  std::istringstream in("*Node\n"
                        "1, 0., 0.\n"
                        "2, 1., 0.\n"
                        "*User Element, Type=U1, Coordinates=2, Nodes=2, Variables=1\n"
                        "1, 2\n"
                        "*Element, Type=U1, Elset=EALL\n"
                        "1, 1, 2\n"
                        "*Step, name=S1\n"
                        "*Static\n"
                        "1., 1.\n"
                        "*Dload\n"
                        "EALL, U3NU, 1.0\n"
                        "*End Step\n");

  Abaqus::InputParser parser;
  parser.parse(in);

  Abaqus::FlatModel model;
  EXPECT_MOOSEERROR_MSG_CONTAINS(model.parse(parser), "Invalid DLOAD type token 'U3NU'");
}
