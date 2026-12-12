//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "AbaqusInputParser.h"
#include "MooseError.h"
#include "MooseStringUtils.h"
#include "MooseUtils.h"

#include <set>

namespace Abaqus
{

HeaderMap::HeaderMap(std::vector<std::string> fields)
{
  fields.erase(fields.begin());
  for (const auto & field : fields)
  {
    if (MooseUtils::trim(field).empty())
      continue;
    const auto pair = MooseUtils::split(field, "=", 1);
    _map[MooseUtils::toLower(MooseUtils::removeExtraWhitespace(pair[0]))] =
        pair.size() == 1 ? "" : MooseUtils::removeExtraWhitespace(pair[1]);
  }
}

bool
HeaderMap::has(const std::string & key) const
{
  return _map.find(MooseUtils::toLower(key)) != _map.end();
}

template <>
bool
HeaderMap::get(const std::string & key) const
{
  const auto it = _map.find(MooseUtils::toLower(key));
  return it != _map.end();
}

std::string
HeaderMap::stringify(const std::string & indent) const
{
  std::string s;
  for (const auto & [key, value] : _map)
    if (value.empty())
      s += indent + key + "\n";
    else
      s += indent + key + " = " + value + "\n";
  return s;
}

/**
 * These sets help the parser distinguish between blocks and options, where
 * options are keyword lines followed by data lines, and blocks are input
 * sections terminated by an `*end xxxx` keyword that can nest other blocks
 * and options.
 */
const static std::set<std::string> abaqus_blocks = {"assembly", "part", "step", "instance"};
const static std::set<std::string> abaqus_options = {
    "amplitude",
    "boundary",
    "dload",
    "element",
    "elset",
    "field",
    "heading",
    "initial conditions",
    "node",
    "nset",
    "output",
    "preprint",
    "restart",
    "static",
    "uel property",
    "user element",
};

void
InputParser::parse(std::istream & in)
{
  // load and preprocess entire file
  loadFile(in);

  _current_line = 0;
  parseBlockInternal(*this);

  // check if this is a flat or assembly based file
  _is_flat = true;
  forAll(nullptr,
         [this](const std::string & key, const BlockNode &)
         {
           // if we find an assembly block, this is not a flat file
           if (key == "assembly")
             _is_flat = false;
         });
}

void
InputParser::loadFile(std::istream & in)
{
  _current_line = 0;

  std::string s, ss;
  while (std::getline(in, s))
  {
    // remove the surrounding whitespace, which includes the carriage return of a CRLF line ending
    ss = MooseUtils::trim(s);

    // skip empty lines and comments
    if (ss.empty() || ss.compare(0, 2, "**") == 0)
      continue;

    // continuation lines
    while (ss.back() == ',')
    {
      // error, expected a continuation line but got EOF
      if (!std::getline(in, s))
        mooseError("Expected a continuation line but got EOF in Abaqus input file");

      ss += MooseUtils::trim(s);
    }

    // split and trim, keeping empty fields since Abaqus data lines are positional
    auto items = MooseUtils::split(ss, ",");
    for (auto & item : items)
      item = MooseUtils::removeExtraWhitespace(item);

    _lines.push_back(items);
  }
}

std::unique_ptr<BlockNode>
InputParser::parseBlock(const std::string & end, const std::vector<std::string> & head_line)
{
  auto node = std::make_unique<BlockNode>(head_line);
  parseBlockInternal(*node, end);
  return node;
}

void
InputParser::parseBlockInternal(BlockNode & node, const std::string & end)
{
  while (_current_line < _lines.size())
  {
    const auto & line = _lines[_current_line];
    if (line[0][0] != '*')
    {
      node._data.push_back(line);
      _current_line++;
      continue;
    }
    const auto keyword = MooseUtils::toLower(line[0].substr(1));

    // subblock end
    if (!end.empty() && keyword == "end " + end)
    {
      _current_line++;
      return;
    }

    if (abaqus_blocks.count(keyword))
    {
      _current_line++;
      node._children.push_back(parseBlock(keyword, line));
    }

    else if (abaqus_options.count(keyword))
    {
      _current_line++;
      node._children.push_back(parseOption(line));
    }

    else if (keyword.compare(0, 4, "end ") == 0)
      mooseError("Unexpected '", line[0], "' in Abaqus input file.");

    else
      mooseError("Unknown keyword '", line[0], "' in Abaqus input file.");
  }

  if (!end.empty())
    mooseError("Missing '*End ", end, "' in Abaqus input file.");
}

std::unique_ptr<OptionNode>
InputParser::parseOption(const std::vector<std::string> & head_line)
{
  auto node = std::make_unique<OptionNode>(head_line);
  while (_current_line < _lines.size())
  {
    const auto & line = _lines[_current_line];
    if (line[0][0] == '*')
      break;
    node->_data.push_back(line);
    _current_line++;
  }
  return node;
}

InputNode::InputNode(const std::vector<std::string> & line)
{
  _type = line[0];
  if (!_type.empty() && _type[0] == '*')
    _type = MooseUtils::toLower(_type.substr(1));
  else if (line[0] != "ROOT")
    mooseError("Invalid line for InputNode: ", Moose::stringify(line));
  _header = HeaderMap(line);
}

std::string
OptionNode::stringify(const std::string & indent) const
{
  std::string s = indent + "<" + _type + ">\n";
  s += _header.stringify(indent + "  ");
  for (const auto & line : _data)
    s += indent + "    " + Moose::stringify(line) + "\n";
  s += indent + "<>\n";
  return s;
}

std::string
BlockNode::stringify(const std::string & indent) const
{
  std::string s = indent + "[" + _type + "]\n";
  s += _header.stringify(indent + "  ");
  for (const auto & child : _children)
    s += child->stringify(indent + "  ");
  s += indent + "[]\n";
  return s;
}

} // namespace Abaqus
